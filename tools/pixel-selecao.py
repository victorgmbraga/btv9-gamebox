#!/usr/bin/env python3
# BTV9: barras de seleção do tema minui com cantos arredondados em pixel art, no tamanho exato em que o ES as
# desenha (grade de 640x360): sem escala, os degraus dos cantos ficam nítidos.
#   pixel-selecao.py PASTA_INC
import os, sys
from PIL import Image, ImageDraw

COR = (0x3a, 0x3d, 0x3a, 255)
CANTO = [3, 2, 1, 1]          # recuo de cada linha a partir da borda (raio de ~4 px)
BARRAS = {"sel-sistemas.png": (320, 20), "sel-jogos.png": (280, 20)}

for nome, (w, h) in BARRAS.items():
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for y in range(h):
        k = max(CANTO[y] if y < len(CANTO) else 0, CANTO[h - 1 - y] if h - 1 - y < len(CANTO) else 0)
        d.line([k, y, w - 1 - k, y], fill=COR)
    im.save(os.path.join(sys.argv[1], nome), optimize=True)
    print(nome, w, h)
