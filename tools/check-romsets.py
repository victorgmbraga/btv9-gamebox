#!/usr/bin/env python3
# BTV9: confere romsets .zip contra vários DATs (FBNeo, MAME 2003, MAME 2003-Plus) por CRC.
# Considera pai (cloneof/romof) e ignora arquivos de BIOS (variantes opcionais).
# uso: check-romsets.py PASTA[,PASTA...] NOME=DAT [NOME=DAT ...]
# saída TSV: zip <tab> NOME:ok|NOME:falta N/M|NOME:- ... <tab> descrição
import sys, os, zipfile, xml.etree.ElementTree as ET
folders = sys.argv[1].split(",")
dats = [a.split("=", 1) for a in sys.argv[2:]]
zips = {}
for f in folders:
    for n in os.listdir(f):
        if n.lower().endswith(".zip"): zips[n[:-4]] = os.path.join(f, n)
cache = {}
def zc(name):
    if name not in cache:
        s = set()
        if name in zips:
            try: s = {format(i.CRC, "08x") for i in zipfile.ZipFile(zips[name]).infolist()}
            except zipfile.BadZipFile: s = set()
        cache[name] = s
    return cache[name]
def load(paths):
    g = {}
    for p in paths.split("+"):
        for x in ET.parse(p).getroot().iter():
            if x.tag in ("game", "machine"): g[x.get("name")] = x
    return g
res = {n: [] for n in zips}; desc = {}
for label, path in dats:
    g = load(path)
    bios = {n for n, x in g.items() if x.get("isbios") == "yes"}
    biosroms = {r.get("crc", "").lower() for n in bios for r in g[n].iter("rom")}
    for n in zips:
        x = g.get(n)
        if x is None: res[n].append(f"{label}:-"); continue
        desc.setdefault(n, x.findtext("description"))
        have = set(zc(n)); p = x.get("cloneof"); r = x.get("romof")
        for c in {p, r, g[p].get("romof") if p in g else None}:
            if c: have |= zc(c)
        need = [r for r in x.iter("rom") if r.get("status") != "nodump" and r.get("crc")
                and r.get("crc").lower() not in biosroms]
        miss = [r for r in need if r.get("crc").lower() not in have]
        res[n].append(f"{label}:ok" if not miss else f"{label}:falta {len(miss)}/{len(need)}")
for n in sorted(zips):
    print(n, " ".join(res[n]), desc.get(n, ""), sep="\t")
