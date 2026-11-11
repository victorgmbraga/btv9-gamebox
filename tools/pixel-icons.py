#!/usr/bin/env python3
# BTV9: gera os ícones de ajuda em pixel art 8x8 (mesma grade da fonte Press Start 2P).
# "#" = pixel aceso. Letras dos botões são "recortadas" do disco.
import sys, os
out = sys.argv[1]

DISK = ["..####..",".######.","########","########","########","########",".######.","..####.."]
TAB  = [".######.","########","########","########","########","########","########","########"]
LET = {  # 4x6, colocadas nas colunas 2-5, linhas 1-6
 "A": [".##.","#..#","#..#","####","#..#","#..#"],
 "B": ["###.","#..#","###.","#..#","#..#","###."],
 "X": ["#..#","#..#",".##.",".##.","#..#","#..#"],
 "Y": ["#..#","#..#",".##.",".##.",".##.",".##."],
 "L": ["#...","#...","#...","#...","#...","####"],
 "R": ["###.","#..#","#..#","###.","#.#.","#..#"],
}
def cut(base, letter):
    g = [list(r) for r in base]
    for y, row in enumerate(LET[letter]):
        for x, c in enumerate(row):
            if c == "#": g[1 + y][2 + x] = "."
    return ["".join(r) for r in g]

ICONS = {
 "button_a": cut(DISK, "A"), "button_b": cut(DISK, "B"),
 "button_x": cut(DISK, "X"), "button_y": cut(DISK, "Y"),
 "button_l": cut(TAB, "L"),  "button_r": cut(TAB, "R"),
 "button_lr": ["###..###","#....#.#","#....##.","####.#.#","........","..####..","..####..","........"],
 "button_start":  ["########","########","........","########","########","........","########","########"],  # ☰ Menu
 "button_select": ["#####...","#...#...","#...#...","#..#####","#####..#","...#...#","...#...#","...#####"],  # ⧉ View
 "dpad_updown":   ["...##...","..####..",".######.","...##...","...##...",".######.","..####..","...##..."],
 "dpad_leftright":["........","..#..#..",".##..##.","########","########",".##..##.","..#..#..","........"],
 "dpad_all":      ["...##...","...##...","...##...","########","########","...##...","...##...","...##..."],
}
for name, g in ICONS.items():
    assert len(g) == 8 and all(len(r) == 8 for r in g), name
    rects = []
    for y, row in enumerate(g):
        x = 0
        while x < 8:  # junta pixels vizinhos da mesma linha num retângulo só
            if row[x] == "#":
                s = x
                while x < 8 and row[x] == "#": x += 1
                rects.append(f'<rect x="{s}" y="{y}" width="{x-s}" height="1"/>')
            else:
                x += 1
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8" viewBox="0 0 8 8" '
           'shape-rendering="crispEdges" fill="#fff">' + "".join(rects) + "</svg>\n")
    open(os.path.join(out, name + ".svg"), "w").write(svg)
    print(name); print("\n".join("  " + r.replace(".", " ").replace("#", "█") for r in g))
