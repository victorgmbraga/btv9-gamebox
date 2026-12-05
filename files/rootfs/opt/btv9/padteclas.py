#!/usr/bin/python3
# BTV9: controle vira as teclas do controle remoto (uinput) para apps que só entendem teclado (YouTube/CatTube e o
# player dele). Só stdlib. Roda enquanto o app estiver aberto:  padteclas.py & app; kill %1
#   direcional / analógico esquerdo  setas (segurar repete)
#   A  OK (Enter; segurar = opções do vídeo)       B  Voltar (Esc)
#   X  apagar (Backspace, no teclado da busca)      Y  opções do vídeo (F2)
#   LB / RB  volta / avança 30 s no vídeo            LT / RT  volta / avança 90 s
# Não "agarra" o controle: o botão Xbox continua fechando o app (btv9-hold-exit).
import fcntl, glob, os, select, signal, struct, sys, time

EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
UI_SET_EVBIT, UI_SET_KEYBIT = 0x40045564, 0x40045565
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502
FMT = "llHHi"; SIZE = struct.calcsize(FMT)

KEY_ESC, KEY_BACKSPACE, KEY_ENTER, KEY_F2 = 1, 14, 28, 60
KEY_UP, KEY_LEFT, KEY_RIGHT, KEY_DOWN = 103, 105, 106, 108
KEY_NEXTSONG, KEY_PREVIOUSSONG, KEY_REWIND, KEY_FASTFORWARD = 163, 165, 168, 208
# botões do controle (xpad: A 304, B 305, X 307, Y 308, LB 310, RB 311) -> tecla
BUTTONS = {304: KEY_ENTER, 305: KEY_ESC, 307: KEY_BACKSPACE, 308: KEY_F2, 310: KEY_REWIND, 311: KEY_FASTFORWARD,
           # direcional como botões (controles que não usam o eixo HAT)
           544: KEY_UP, 545: KEY_DOWN, 546: KEY_LEFT, 547: KEY_RIGHT}
TRIGGERS = {2: KEY_PREVIOUSSONG, 5: KEY_NEXTSONG}  # LT / RT
OUT_KEYS = sorted(set(BUTTONS.values()) | set(TRIGGERS.values()))
STICK_ON, STICK_OFF = 0.5, 0.35  # histerese do analógico como seta


def absinfo(fd, axis):
    _, lo, hi, _, _, _ = struct.unpack("6i", fcntl.ioctl(fd, 0x80184540 + axis, b"\0" * 24))
    return lo, hi


out = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(out, UI_SET_EVBIT, EV_KEY)
for k in OUT_KEYS:
    fcntl.ioctl(out, UI_SET_KEYBIT, k)
os.write(out, struct.pack("80sHHHHi", b"BTV9 padteclas", 0x06, 0x1209, 0x0b7a, 1, 0) + b"\0" * (4 * 64 * 4))
fcntl.ioctl(out, UI_DEV_CREATE)
signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))  # o lançador encerra com kill

down = {}  # tecla -> fontes que a seguram (o mesmo direcional pode vir do HAT e do analógico)


def hold(key, source, on):
    srcs = down.setdefault(key, set())
    was = bool(srcs)
    (srcs.add if on else srcs.discard)(source)
    if bool(srcs) != was:
        os.write(out, struct.pack(FMT, 0, 0, EV_KEY, key, 1 if srcs else 0))
        os.write(out, struct.pack(FMT, 0, 0, EV_SYN, 0, 0))


class Pad:
    def __init__(self, path):
        self.path = os.path.realpath(path)
        self.fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        self.norm = {}
        for a in (0, 1, 2, 5, 16, 17):
            try:
                self.norm[a] = absinfo(self.fd, a)
            except OSError:
                pass
        self.stick = {}  # tecla de seta -> segurada pelo analógico

    def axis(self, a, v):
        lo, hi = self.norm.get(a, (-32768, 32767))
        if a in TRIGGERS:
            hold(TRIGGERS[a], self, (v - lo) / max(1, hi - lo) > 0.5)
        elif a in (16, 17):  # direcional (HAT): -1, 0, 1
            neg, pos = (KEY_LEFT, KEY_RIGHT) if a == 16 else (KEY_UP, KEY_DOWN)
            hold(neg, (self, "hat"), v < 0)
            hold(pos, (self, "hat"), v > 0)
        elif a in (0, 1):
            x = max(-1.0, min(1.0, v / max(abs(lo), hi)))
            neg, pos = (KEY_LEFT, KEY_RIGHT) if a == 0 else (KEY_UP, KEY_DOWN)
            for key, val in ((neg, -x), (pos, x)):
                on = val > (STICK_OFF if self.stick.get(key) else STICK_ON)
                self.stick[key] = on
                hold(key, (self, "stick"), on)

    def release_all(self):
        for key, srcs in down.items():
            for s in [s for s in srcs if s is self or (isinstance(s, tuple) and s[0] is self)]:
                hold(key, s, False)


pads = {}  # fd -> Pad
last_scan = 0.0
try:
    while True:
        now = time.monotonic()
        if now - last_scan > 2:  # o 8BitDo dorme e reconecta: procura controles novos
            known = {p.path for p in pads.values()}
            for path in glob.glob("/dev/input/by-id/*-event-joystick"):
                if os.path.realpath(path) not in known:
                    try:
                        p = Pad(path)
                        pads[p.fd] = p
                    except OSError:
                        pass
            last_scan = now
        ready = select.select(list(pads), [], [], 1.0)[0] if pads else (time.sleep(1) or [])
        for fd in ready:
            p = pads[fd]
            try:
                data = os.read(fd, SIZE * 64)
            except OSError:  # controle desconectou: solta o que ele segurava
                p.release_all()
                os.close(fd)
                del pads[fd]
                continue
            for i in range(0, len(data) - SIZE + 1, SIZE):
                _, _, t, c, v = struct.unpack(FMT, data[i:i + SIZE])
                if t == EV_KEY and c in BUTTONS and v in (0, 1):
                    hold(BUTTONS[c], (p, c), v == 1)
                elif t == EV_ABS:
                    p.axis(c, v)
except (KeyboardInterrupt, SystemExit):
    pass
finally:
    fcntl.ioctl(out, UI_DEV_DESTROY)
    os.close(out)
    sys.exit(0)
