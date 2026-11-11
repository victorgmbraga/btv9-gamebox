#!/usr/bin/python3
# BTV9: controle vira mouse + teclado (uinput) para jogos que só funcionam com mouse (OpenTTD).
# Só stdlib. Roda enquanto o jogo estiver aberto:  padmouse.py & jogo; kill %1
#   analógico esquerdo  move o cursor (inclinar pouco = devagar)
#   analógico direito / D-pad  setas (rolam o mapa)
#   A clique esquerdo (segurar = arrastar)     B clique direito
#   X Delete (fecha as janelas)                Y Enter
#   LB / RB  roda do mouse (afastar / aproximar)
#   LT Shift   RT Ctrl                          Start Esc   View Pause
# Não "agarra" o controle: o botão Xbox continua fechando o jogo (btv9-hold-exit).
import fcntl, glob, os, select, struct, sys, time

EV_SYN, EV_KEY, EV_REL, EV_ABS = 0, 1, 2, 3
REL_X, REL_Y, REL_WHEEL = 0, 1, 8
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_RELBIT = 0x40045564, 0x40045565, 0x40045566
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502
FMT = "llHHi"; SIZE = struct.calcsize(FMT)

BTN_LEFT, BTN_RIGHT = 272, 273
KEY_ESC, KEY_ENTER, KEY_LEFTCTRL, KEY_LEFTSHIFT, KEY_DELETE, KEY_PAUSE = 1, 28, 29, 42, 111, 119
KEY_UP, KEY_LEFT, KEY_RIGHT, KEY_DOWN = 103, 105, 106, 108
# botões do controle (xpad) -> tecla/botão de saída
BUTTONS = {304: BTN_LEFT, 317: BTN_LEFT, 305: BTN_RIGHT, 307: KEY_DELETE, 308: KEY_ENTER,
           315: KEY_ESC, 314: KEY_PAUSE}
WHEEL = {310: -1, 311: 1}  # LB afasta, RB aproxima
OUT_KEYS = [BTN_LEFT, BTN_RIGHT, KEY_ESC, KEY_ENTER, KEY_LEFTCTRL, KEY_LEFTSHIFT, KEY_DELETE, KEY_PAUSE,
            KEY_UP, KEY_LEFT, KEY_RIGHT, KEY_DOWN]

def find_pad():
    pads = glob.glob("/dev/input/by-id/*-event-joystick")
    return pads[0] if pads else None

def absinfo(fd, axis):
    buf = fcntl.ioctl(fd, 0x80184540 + axis, b"\0" * 24)
    _, lo, hi, _, _, _ = struct.unpack("6i", buf)
    return lo, hi

out = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
for t in (EV_KEY, EV_REL):
    fcntl.ioctl(out, UI_SET_EVBIT, t)
for k in OUT_KEYS:
    fcntl.ioctl(out, UI_SET_KEYBIT, k)
for r in (REL_X, REL_Y, REL_WHEEL):
    fcntl.ioctl(out, UI_SET_RELBIT, r)
dev = struct.pack("80sHHHHi", b"BTV9 padmouse", 0x06, 0x1209, 0x0b79, 1, 0) + b"\0" * (4 * 64 * 4)
os.write(out, dev)
fcntl.ioctl(out, UI_DEV_CREATE)

def emit(t, c, v):
    os.write(out, struct.pack(FMT, 0, 0, t, c, v))

def syn():
    emit(EV_SYN, 0, 0)

pad = None
norm = {}            # eixo -> (lo, hi)
axis = {}            # eixo -> valor normalizado (-1..1 ou 0..1)
arrows = {}          # tecla de seta -> pressionada?
mods = {}            # 2/5 (gatilhos) -> pressionado?
frac = [0.0, 0.0]

def set_key(code, down):
    emit(EV_KEY, code, 1 if down else 0)
    syn()

def open_pad():
    global pad, norm
    p = find_pad()
    if not p:
        return
    try:
        pad = os.open(p, os.O_RDONLY | os.O_NONBLOCK)
    except OSError:
        return
    norm = {}
    for a in (0, 1, 2, 3, 4, 5, 16, 17):
        try:
            norm[a] = absinfo(pad, a)
        except OSError:
            pass

def norm_axis(a, v):
    lo, hi = norm.get(a, (-32768, 32767))
    if lo >= 0:  # gatilho
        return (v - lo) / max(1, hi - lo)
    return max(-1.0, min(1.0, v / max(abs(lo), hi)))

def update_arrows():
    want = {
        KEY_LEFT: axis.get(3, 0) < -0.5 or axis.get(16, 0) < 0,
        KEY_RIGHT: axis.get(3, 0) > 0.5 or axis.get(16, 0) > 0,
        KEY_UP: axis.get(4, 0) < -0.5 or axis.get(17, 0) < 0,
        KEY_DOWN: axis.get(4, 0) > 0.5 or axis.get(17, 0) > 0,
    }
    for k, down in want.items():
        if arrows.get(k, False) != down:
            arrows[k] = down
            set_key(k, down)
    for a, k in ((2, KEY_LEFTSHIFT), (5, KEY_LEFTCTRL)):
        down = axis.get(a, 0) > 0.4
        if mods.get(a, False) != down:
            mods[a] = down
            set_key(k, down)

try:
    last = time.monotonic()
    while True:
        if pad is None:
            open_pad()
            if pad is None:
                time.sleep(1)
                continue
        moving = abs(axis.get(0, 0)) > 0.12 or abs(axis.get(1, 0)) > 0.12
        ready = select.select([pad], [], [], 0.01 if moving else 0.5)[0]
        if ready:
            try:
                data = os.read(pad, SIZE * 64)
            except OSError:
                os.close(pad); pad = None; axis.clear(); continue
            for i in range(0, len(data) - SIZE + 1, SIZE):
                _, _, t, c, v = struct.unpack(FMT, data[i:i + SIZE])
                if t == EV_KEY and c in BUTTONS and v in (0, 1):
                    set_key(BUTTONS[c], v == 1)
                elif t == EV_KEY and c in WHEEL and v == 1:
                    emit(EV_REL, REL_WHEEL, WHEEL[c]); syn()
                elif t == EV_ABS:
                    axis[c] = norm_axis(c, v)
                    if c not in (0, 1):
                        update_arrows()
        # cursor: curva quadrática, até ~900 px/s
        now = time.monotonic(); dt = min(0.05, now - last); last = now
        moved = False
        for i, a in enumerate((0, 1)):
            x = axis.get(a, 0)
            if abs(x) < 0.12:
                frac[i] = 0.0; continue
            s = (abs(x) - 0.12) / 0.88
            frac[i] += (1 if x > 0 else -1) * (60 + 840 * s * s) * dt
            step = int(frac[i]); frac[i] -= step
            if step:
                emit(EV_REL, REL_X if i == 0 else REL_Y, step); moved = True
        if moved:
            syn()
except KeyboardInterrupt:
    pass
finally:
    fcntl.ioctl(out, UI_DEV_DESTROY)
    os.close(out)
    sys.exit(0)
