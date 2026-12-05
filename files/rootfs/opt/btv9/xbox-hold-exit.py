#!/usr/bin/python3
# BTV9: segurar o botão Xbox (BTN_MODE) por HOLD_SECS, ou o Home do controle remoto (KEY_HOMEPAGE) por
# REMOTE_HOLD_SECS, fecha o jogo ou app em execução (RetroArch, jogo nativo, Kodi, YouTube), voltando ao
# EmulationStation. Só stdlib.
import glob, os, select, struct, subprocess, time

HOLD_SECS = 5.0
# Os controles 8BitDo desligam com o Home segurado por ~3 s: neles, o jogo fecha antes disso.
HOLD_SECS_VENDOR = {0x2DC8: 1.5}
# Controle remoto original: teclado virtual do nec-remote (docs/09-controle-remoto.md). Ele repete a tecla a cada
# ~108 ms enquanto ela fica segurada e só a solta se a repetição parar, então o tempo segurado é confiável.
REMOTE_NAME = "nec-2g4-remote"
REMOTE_HOLD_SECS = 3.0
BTN_MODE = 316
KEY_HOMEPAGE = 172
EV_KEY = 1
EVENT_FMT = "llHHi"
EVENT_SIZE = struct.calcsize(EVENT_FMT)
GAMES = ["cage", "retroarch", "dsda-doom", "scummvm", "quakespasm", "openttd", "sm64", "Lighthouse", "mupen64plus",
         "kodi.bin", "gta2.aarch64", "re3", "reVC", "devilutionx", "pd.arm64", "wipegame", "zelda3", "smw", "sm",
         "openmw"]


def hold_secs(path):
    # tempo do fabricante do controle (/sys/class/input/eventN/device/id/vendor)
    try:
        event = os.path.basename(os.path.realpath(path))
        with open(f"/sys/class/input/{event}/device/id/vendor") as f:
            return HOLD_SECS_VENDOR.get(int(f.read(), 16), HOLD_SECS)
    except (OSError, ValueError):
        return HOLD_SECS


def exit_devices():
    """(caminho, botão que fecha, segundos segurado) de cada controle e do controle remoto conectados."""
    for path in glob.glob("/dev/input/by-id/*-event-joystick"):
        yield path, BTN_MODE, hold_secs(path)
    # o teclado virtual do controle remoto não tem link em by-id: procura pelo nome
    for name_file in glob.glob("/sys/class/input/event*/device/name"):
        try:
            with open(name_file) as f:
                if f.read().strip() != REMOTE_NAME:
                    continue
        except OSError:
            continue
        yield "/dev/input/" + name_file.split("/")[4], KEY_HOMEPAGE, REMOTE_HOLD_SECS


def open_new_devices(fds):
    # abre dispositivos novos sem fechar os que já estão abertos
    known = {os.path.realpath(path) for path, _, _ in fds.values()}
    for path, code, secs in exit_devices():
        if os.path.realpath(path) in known:
            continue
        try:
            fds[os.open(path, os.O_RDONLY | os.O_NONBLOCK)] = (path, code, secs)
        except OSError:
            pass


def close_game():
    for name in GAMES:
        subprocess.run(["pkill", "-TERM", "-x", name], check=False)


fds = {}         # fd -> (caminho, botão, segundos)
pressed = {}     # fd -> instante em que o botão foi apertado
fired = set()    # fds cujo aperto atual já fechou o jogo
last_scan = 0.0
while True:
    now = time.monotonic()
    if now - last_scan > 3:  # pega o controle se ele reconectar (e o remoto, se o nec-remote reiniciar)
        open_new_devices(fds)
        last_scan = now
    timeout = 0.1 if pressed else 1.0
    ready = select.select(list(fds), [], [], timeout)[0] if fds else (time.sleep(1) or [])
    for fd in ready:
        try:
            data = os.read(fd, EVENT_SIZE * 64)
        except OSError:  # dispositivo desconectou
            os.close(fd)
            del fds[fd]
            pressed.pop(fd, None)
            fired.discard(fd)
            continue
        code = fds[fd][1]
        for i in range(0, len(data) - EVENT_SIZE + 1, EVENT_SIZE):
            _, _, etype, ecode, value = struct.unpack(EVENT_FMT, data[i:i + EVENT_SIZE])
            if etype != EV_KEY or ecode != code:
                continue
            if value == 1:
                pressed[fd] = time.monotonic()
                fired.discard(fd)
            elif value == 0:
                pressed.pop(fd, None)
            # value 2 (repetição do teclado) mantém o aperto
    now = time.monotonic()
    for fd, t in list(pressed.items()):
        if fd not in fired and now - t >= fds[fd][2]:
            close_game()
            fired.add(fd)
