#!/usr/bin/env python3
# BTV9: teclado virtual temporário (uinput) para navegar no ES sem controle.
# Uso: vkeys.py enter down down esc ...   (espera 0,6 s entre teclas)
import fcntl, os, struct, sys, time
KEYS = {"enter": 28, "esc": 1, "up": 103, "down": 108, "left": 105, "right": 106, "f1": 59, "f2": 60, "f12": 88}
UI_SET_EVBIT, UI_SET_KEYBIT, UI_DEV_CREATE, UI_DEV_DESTROY = 0x40045564, 0x40045565, 0x5501, 0x5502
EV_SYN, EV_KEY = 0, 1
fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
for code in range(1, 128):  # teclado completo, para o udev classificar como teclado
    fcntl.ioctl(fd, UI_SET_KEYBIT, code)
dev = struct.pack("80sHHHHi", b"btv9-vkeys", 3, 0x1, 0x1, 1, 0) + b"\0" * (4 * 64 * 4)
os.write(fd, dev)
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(float(os.environ.get("VK_WAIT", "3")))  # tempo para o SDL detectar o teclado
def ev(t, c, v):
    os.write(fd, struct.pack("llHHi", 0, 0, t, c, v))
# o primeiro evento de um teclado recém-detectado se perde: manda antes uma tecla sem função
for k in ["f12"] + sys.argv[1:]:
    c = KEYS[k]
    ev(EV_KEY, c, 1); ev(EV_SYN, 0, 0); time.sleep(0.08)
    ev(EV_KEY, c, 0); ev(EV_SYN, 0, 0); time.sleep(0.6)
fcntl.ioctl(fd, UI_DEV_DESTROY)
os.close(fd)
