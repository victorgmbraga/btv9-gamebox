#!/usr/bin/python3
# BTV9: segurar o botão Xbox (BTN_MODE) por HOLD_SECS fecha o jogo em execução
# (RetroArch, dsda-doom ou jogo nativo), voltando ao EmulationStation. Só stdlib.
import glob, os, select, struct, subprocess, time

HOLD_SECS = 5.0
# Os controles 8BitDo desligam com o Home segurado por ~3 s: neles, o jogo fecha antes disso.
HOLD_SECS_VENDOR = {0x2DC8: 1.5}
BTN_MODE = 316
EV_KEY = 1
EVENT_FMT = "llHHi"
EVENT_SIZE = struct.calcsize(EVENT_FMT)
GAMES = ["cage", "retroarch", "dsda-doom", "scummvm", "quakespasm", "openttd", "sm64", "Lighthouse", "mupen64plus", "kodi.bin", "gta2.aarch64"]

def hold_secs(path):
    # tempo do fabricante do controle (/sys/class/input/eventN/device/id/vendor)
    try:
        event = os.path.basename(os.path.realpath(path))
        with open(f"/sys/class/input/{event}/device/id/vendor") as f:
            return HOLD_SECS_VENDOR.get(int(f.read(), 16), HOLD_SECS)
    except (OSError, ValueError):
        return HOLD_SECS

def open_new_pads(fds):
    # abre controles novos sem fechar os que já estão abertos
    known = {path for path, _ in fds.values()}
    for path in glob.glob("/dev/input/by-id/*-event-joystick"):
        if path in known:
            continue
        try:
            fds[os.open(path, os.O_RDONLY | os.O_NONBLOCK)] = (path, hold_secs(path))
        except OSError:
            pass

def close_game():
    for name in GAMES:
        subprocess.run(["pkill", "-TERM", "-x", name], check=False)

fds, pressed_at, hold, fired, last_scan = {}, None, HOLD_SECS, False, 0.0
while True:
    now = time.monotonic()
    if now - last_scan > 3:  # pega o controle se ele reconectar
        open_new_pads(fds)
        last_scan = now
    timeout = 0.1 if pressed_at else 1.0
    ready = select.select(list(fds), [], [], timeout)[0] if fds else (time.sleep(1) or [])
    for fd in ready:
        try:
            data = os.read(fd, EVENT_SIZE * 64)
        except OSError:  # controle desconectou
            os.close(fd)
            del fds[fd]
            pressed_at = None
            continue
        if not data:
            continue
        for i in range(0, len(data) - EVENT_SIZE + 1, EVENT_SIZE):
            _, _, etype, code, value = struct.unpack(EVENT_FMT, data[i:i + EVENT_SIZE])
            if etype == EV_KEY and code == BTN_MODE:
                if value == 1:
                    pressed_at, hold, fired = time.monotonic(), fds[fd][1], False
                elif value == 0:
                    pressed_at = None
    if pressed_at and not fired and time.monotonic() - pressed_at >= hold:
        close_game()
        fired = True
