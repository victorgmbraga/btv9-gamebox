#!/usr/bin/env python3
# BTV9: gera as molduras retas (nine-patch 48x48) dos menus do ES em resources/
import struct, sys, zlib

def png(path, fill, border):
    W = H = 48
    rows = b""
    for y in range(H):
        row = b"\x00"
        for x in range(W):
            edge = x == 0 or y == 0 or x == W - 1 or y == H - 1
            row += bytes(border if edge else fill)
        rows += row
    def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) \
        + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")
    open(path, "wb").write(data)

res = sys.argv[1] if len(sys.argv) > 1 else "resources"
png(f"{res}/frame.png",         (0, 0, 0, 255),       (0x7C, 0x7E, 0x7C, 255))  # fundo preto, borda cinza
png(f"{res}/button.png",        (0, 0, 0, 255),       (0x7C, 0x7E, 0x7C, 255))  # botão sem foco
png(f"{res}/button_filled.png", (0x3A, 0x3D, 0x3A, 255), (0x3A, 0x3D, 0x3A, 255))  # botão com foco
