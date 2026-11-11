#!/usr/bin/env python3
# BTV9: teclado virtual persistente (uinput) para testar o ES sem controle.
# Inicia: python3 vkeyd.py &   Envia: echo "enter down" > /tmp/vk.fifo   Encerra: echo quit > /tmp/vk.fifo
import fcntl, os, struct, time
KEYS = {"enter": 28, "esc": 1, "up": 103, "down": 108, "left": 105, "right": 106, "f1": 59, "f2": 60}
UI_SET_EVBIT, UI_SET_KEYBIT, UI_DEV_CREATE, UI_DEV_DESTROY = 0x40045564, 0x40045565, 0x5501, 0x5502
FIFO = "/tmp/vk.fifo"
fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, 1)
for code in range(1, 128):
    fcntl.ioctl(fd, UI_SET_KEYBIT, code)
os.write(fd, struct.pack("80sHHHHi", b"btv9-vkeyd", 3, 0x1, 0x1, 1, 0) + b"\0" * (4 * 64 * 4))
fcntl.ioctl(fd, UI_DEV_CREATE)
def ev(t, c, v): os.write(fd, struct.pack("llHHi", 0, 0, t, c, v))
if not os.path.exists(FIFO): os.mkfifo(FIFO)
try:
    while True:
        with open(FIFO) as f:
            for word in f.read().split():
                if word == "quit": raise SystemExit
                c = KEYS[word]
                ev(1, c, 1); ev(0, 0, 0); time.sleep(0.08)
                ev(1, c, 0); ev(0, 0, 0); time.sleep(0.5)
finally:
    fcntl.ioctl(fd, UI_DEV_DESTROY); os.close(fd); os.unlink(FIFO)
