#!/usr/bin/env python3
# BTV9: o TyrQuake recusa o gfx/colormap.lmp do LibreQuake (16384 bytes; o do Quake original tem 16385).
# Lê o colormap dos paks do LibreQuake e grava id1/pak2.pak com a versão de 16385 bytes.
# Uso: quake-colormap.py /media/JOGOS/nativos/quake/id1
import struct, sys
base = sys.argv[1]
data = None
for name in ("pak1.pak", "pak0.pak"):
    with open(f"{base}/{name}", "rb") as f:
        magic, off, size = struct.unpack("<4sii", f.read(12))
        f.seek(off)
        for _ in range(size // 64):
            n, o, l = struct.unpack("<56sii", f.read(64))
            if n.split(b"\0")[0] == b"gfx/colormap.lmp":
                f.seek(o); data = f.read(l); break
    if data:
        break
if data is None:
    sys.exit("colormap.lmp não encontrado")
if len(data) == 16384:
    data += b"\x20"
entry = struct.pack("<56sii", b"gfx/colormap.lmp", 12, len(data))
with open(f"{base}/pak2.pak", "wb") as f:
    f.write(struct.pack("<4sii", b"PACK", 12 + len(data), 64) + data + entry)
print("pak2.pak ok")
