#!/usr/bin/env python3
# BTV9: planeja a organização de uma pasta de ROMs nas pastas do cartão JOGOS.
# uso: plan-roms.py SAÍDA [PASTA_DE_ROMS (padrão ~/Downloads/Roms)]
# DATs: work/src/cores/fbneo/dats (build-cores.sh fbneo) e work/dl/dats/mame2003*.xml (BTV9_WORK muda "work")
# Saída: plan.tsv (origem<TAB>destino relativo), trash.txt, names-<sistema>.tsv (zip<TAB>nome)
import os, re, sys, zipfile, xml.etree.ElementTree as ET
OUT = sys.argv[1]; SRC = os.path.expanduser(sys.argv[2] if len(sys.argv) > 2 else "~/Downloads/Roms")
W = os.environ.get("BTV9_WORK") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "work")
F = os.path.join(W, "src/cores/fbneo/dats/FinalBurn Neo (ClrMame Pro XML, ")
DATS = {"fbneo": [F + "Arcade only).dat", F + "Neogeo only).dat"],
        "m2003": [os.path.join(W, "dl/dats/mame2003.xml")],
        "m2003p": [os.path.join(W, "dl/dats/mame2003-plus.xml")]}
SIMPLE = {"ATARI": "atari2600", "FC": "nes", "SFC": "snes", "GB": "gb", "GBC": "gbc", "GBA": "gba",
          "MD": "megadrive", "MS": "mastersystem", "GG": "gamegear", "PCE": "pcengine",
          "PCECD": "pcenginecd", "SEGACD": "segacd"}
plan, trash = [], []
def add(src, dst): plan.append((src, dst))
# consoles simples
for d, sysname in SIMPLE.items():
    for n in sorted(os.listdir(os.path.join(SRC, d))):
        if n.startswith("."): continue
        p = os.path.join(SRC, d, n)
        if n.lower().endswith(".zip") and any(x.lower().endswith(".fds") for x in zipfile.ZipFile(p).namelist()):
            trash.append((p, "Famicom Disk System: falta a BIOS disksys.rom")); continue
        add(p, f"{sysname}/{n}")
# PS1: discos de jogos multi-disco ficam em psx/.multidisco (pasta oculta, o ES não lista)
for n in sorted(os.listdir(os.path.join(SRC, "PS"))):
    if n.endswith(".chd"): add(os.path.join(SRC, "PS", n), f"psx/{n}")
for n in sorted(os.listdir(os.path.join(SRC, "PS/_hidden/multi-disc"))):
    add(os.path.join(SRC, "PS/_hidden/multi-disc", n), f"psx/.multidisco/{n}")
for n in sorted(os.listdir(os.path.join(SRC, "PS"))):
    if n.endswith(".m3u"): add(os.path.join(SRC, "PS", n), f"psx/{n}#m3u")
# BIOS -> bios/ (diretório de sistema do RetroArch)
for n in sorted(os.listdir(os.path.join(SRC, "BIOS"))):
    add(os.path.join(SRC, "BIOS", n), f"bios/{n}")
# arcade
zips = {}
for d in ("ARCADE", "NEOGEO"):
    for n in os.listdir(os.path.join(SRC, d)):
        if n.endswith(".zip"): zips[n[:-4]] = os.path.join(SRC, d, n)
crc = {}
def zc(n):
    if n not in crc: crc[n] = {format(i.CRC, "08x") for i in zipfile.ZipFile(zips[n]).infolist()} if n in zips else set()
    return crc[n]
db = {}
for k, paths in DATS.items():
    g = {}
    for p in paths:
        for x in ET.parse(p).getroot().iter("game"): g[x.get("name")] = x
    db[k] = g
def deps(k, n):
    g = db[k]; x = g[n]; out = []
    for c in (x.get("cloneof"), x.get("romof")):
        if c and c not in out: out.append(c)
    p = x.get("cloneof")
    if p in g and g[p].get("romof") and g[p].get("romof") not in out: out.append(g[p].get("romof"))
    return out
def ok(k, n):
    g = db[k]
    if n not in g or g[n].get("isbios") == "yes": return False
    bios = {r.get("crc", "").lower() for b, x in g.items() if x.get("isbios") == "yes" for r in x.iter("rom")}
    have = set(zc(n))
    for c in deps(k, n): have |= zc(c)
    return all(r.get("crc").lower() in have for r in g[n].iter("rom")
               if r.get("status") != "nodump" and r.get("crc") and r.get("crc").lower() not in bios)
names = {"arcade": {}, "mame": {}}
placed, needed = {}, {}
for n in sorted(zips):
    if ok("fbneo", n): placed[n] = ("arcade", "fbneo")
    elif ok("m2003", n): placed[n] = ("mame", "m2003")
    elif ok("m2003p", n): placed[n] = ("mame", "m2003p")
for n, (folder, k) in placed.items():
    d = db[k][n].findtext("description")
    names[folder][n] = re.sub(r"\s*\([^)]*\)\s*$", "", d).strip() or d
    for c in deps(k, n):
        if c in zips and c not in placed:
            isb = db[k].get(c) is not None and db[k][c].get("isbios") == "yes"
            needed.setdefault(c, set()).add("bios/fbneo" if (isb and folder == "arcade") else (f"bios-mame:{folder}" if isb else f"pai:{folder}"))
        elif c in placed and placed[c][0] != folder:
            needed.setdefault(c, set()).add(f"pai:{folder}")
for n, (folder, k) in placed.items(): add(zips[n], f"{folder}/{n}.zip")
extra = []
for c, where in needed.items():
    for w in where:
        if w == "bios/fbneo": add(zips[c], f"bios/fbneo/{c}.zip")
        elif w.startswith("bios-mame:"): add(zips[c], f"{w.split(':')[1]}/{c}.zip"); extra.append(f"BIOS do MAME na pasta do jogo: {c}")
        else:
            # pai que não roda sozinho: em vez de listá-lo, junta os arquivos dele no zip do clone
            folder = w.split(":")[1]
            for n, (fo, k) in placed.items():
                if fo == folder and c in deps(k, n):
                    plan.remove((zips[n], f"{folder}/{n}.zip")); add(zips[n] + "|" + zips[c], f"{folder}/{n}.zip#merge")
                    extra.append(f"{n}: arquivos do pai {c} incluídos no zip")
for n in sorted(zips):
    if n not in placed and n not in needed:
        trash.append((zips[n], "romset incompleto (FBNeo, MAME 2003 e 2003-Plus)"))
os.makedirs(OUT, exist_ok=True)
with open(f"{OUT}/mame2003plus.txt", "w") as f:
    for n, (fo, k) in sorted(placed.items()):
        if k == "m2003p": f.write(n + "\n")
with open(f"{OUT}/plan.tsv", "w") as f:
    for s, d in plan: f.write(f"{s}\t{d}\n")
with open(f"{OUT}/trash.txt", "w") as f:
    for s, why in trash: f.write(f"{s}\t{why}\n")
for k, v in names.items():
    with open(f"{OUT}/names-{k}.tsv", "w") as f:
        for n, d in sorted(v.items()): f.write(f"{n}\t{d}\n")
print("arquivos a copiar:", len(plan), "| lixeira:", len(trash))
print("arcade (FBNeo):", len(names["arcade"]), "| mame (MAME 2003):", len(names["mame"]))
print("\n".join(sorted(set(extra))))
