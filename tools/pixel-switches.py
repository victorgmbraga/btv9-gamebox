#!/usr/bin/env python3
# BTV9: interruptor (16x8) e caixas de seleção (8x8) em pixel art para os menus do ES.
# "#" = pixel aceso, na cor dos textos do menu (a barra de seleção clareia ao somar).
import os, sys
out = sys.argv[1]
COLOR = "#bcbebc"
ICONS = {
 "off": ["################",
         "#..............#",
         "#.####.........#",
         "#.####.........#",
         "#.####.........#",
         "#.####.........#",
         "#..............#",
         "################"],
 "on":  ["################",
         "################",
         "##########....##",
         "##########....##",
         "##########....##",
         "##########....##",
         "################",
         "################"],
 "checkbox_unchecked": ["########","#......#","#......#","#......#","#......#","#......#","#......#","########"],
 "checkbox_checked":   ["########","#......#","#.####.#","#.####.#","#.####.#","#.####.#","#......#","########"],
}
for name, g in ICONS.items():
    w, h = len(g[0]), len(g)
    assert all(len(r) == w for r in g), name
    rects = []
    for y, row in enumerate(g):
        x = 0
        while x < w:
            if row[x] == "#":
                s = x
                while x < w and row[x] == "#": x += 1
                rects.append(f'<rect x="{s}" y="{y}" width="{x-s}" height="1"/>')
            else:
                x += 1
    open(os.path.join(out, name + ".svg"), "w").write(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
        f'shape-rendering="crispEdges" fill="{COLOR}">' + "".join(rects) + "</svg>\n")
    print(name); print("\n".join("  " + r.replace(".", " ").replace("#", "█") for r in g))
