#!/usr/bin/env python3
# BTV9: controle Xbox virtual (uinput) para testar o ES sem o controle físico.
# Mesmo nome/IDs do controle real, então o ES usa a configuração existente.
# Inicia: systemd-run --unit=btv9-vpad python3 vpad.py
# Envia:  echo "a down down b guide+select" > /tmp/vpad.fifo     Encerra: echo quit > /tmp/vpad.fifo
import fcntl, os, struct, time
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
BTN = [59, 60, 103, 108, 105, 106, 28, 14, 304, 305, 307, 308, 310, 311, 314, 315, 316, 317, 318, 167]  # A B X Y LB RB View Menu Xbox L3 R3 Share
CMD_BTN = {"f1": 59, "f2": 60, "kup": 103, "kdown": 108, "kleft": 105, "kright": 106, "kenter": 28, "kback": 14, "a": 304, "b": 305, "x": 307, "y": 308, "lb": 310, "rb": 311, "select": 314, "start": 315, "guide": 316}
CMD_HAT = {"up": (17, -1), "down": (17, 1), "left": (16, -1), "right": (16, 1)}
AXES = {0: (-32768, 32767), 1: (-32768, 32767), 2: (0, 1023), 3: (-32768, 32767), 4: (-32768, 32767), 5: (0, 1023), 16: (-1, 1), 17: (-1, 1)}
FIFO = "/tmp/vpad.fifo"

fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_ABS)
for b in BTN: fcntl.ioctl(fd, UI_SET_KEYBIT, b)
absmax, absmin = [0] * 64, [0] * 64
for a, (lo, hi) in AXES.items():
    fcntl.ioctl(fd, UI_SET_ABSBIT, a); absmin[a], absmax[a] = lo, hi
dev = struct.pack("80sHHHHi", b"Microsoft Xbox Series S|X Controller", 0x03, 0x045e, 0x0b12, 0x0509, 0)
dev += struct.pack("64i", *absmax) + struct.pack("64i", *absmin) + struct.pack("64i", *[0] * 64) + struct.pack("64i", *[0] * 64)
os.write(fd, dev)
fcntl.ioctl(fd, UI_DEV_CREATE)

def ev(t, c, v): os.write(fd, struct.pack("llHHi", 0, 0, t, c, v))
def syn(): ev(EV_SYN, 0, 0)
if not os.path.exists(FIFO): os.mkfifo(FIFO)
try:
    while True:
        with open(FIFO) as f:
            for w in f.read().split():
                if w == "quit": raise SystemExit
                if "+" in w and all(b in CMD_BTN for b in w.split("+")):  # combinação: guide+select
                    bs = [CMD_BTN[b] for b in w.split("+")]
                    for b in bs: ev(EV_KEY, b, 1); syn(); time.sleep(0.05)
                    time.sleep(0.2)
                    for b in reversed(bs): ev(EV_KEY, b, 0); syn()
                elif w in CMD_BTN:
                    ev(EV_KEY, CMD_BTN[w], 1); syn(); time.sleep(0.1); ev(EV_KEY, CMD_BTN[w], 0); syn()
                elif w in CMD_HAT:
                    a, v = CMD_HAT[w]; ev(EV_ABS, a, v); syn(); time.sleep(0.1); ev(EV_ABS, a, 0); syn()
                time.sleep(0.5)
finally:
    fcntl.ioctl(fd, UI_DEV_DESTROY); os.close(fd)
    if os.path.exists(FIFO): os.unlink(FIFO)
