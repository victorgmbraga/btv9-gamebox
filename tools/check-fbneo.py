#!/usr/bin/env python3
# BTV9: confere romsets .zip contra os DATs do FBNeo (por CRC), considerando pai e BIOS.
# uso: check-fbneo.py DATDIR PASTA... -> imprime "OK|FALTA|DESCONHECIDO <zip> <detalhe>"
import sys, os, zipfile, xml.etree.ElementTree as ET
datdir, folders = sys.argv[1], sys.argv[2:]
games = {}
for dat in ("FinalBurn Neo (ClrMame Pro XML, Arcade only).dat", "FinalBurn Neo (ClrMame Pro XML, Neogeo only).dat"):
    for g in ET.parse(os.path.join(datdir, dat)).getroot().iter("game"):
        games[g.get("name")] = g
zips = {}
for f in folders:
    for n in os.listdir(f):
        if n.lower().endswith(".zip"):
            zips[n[:-4]] = os.path.join(f, n)
crcs = {}
def zcrcs(name):
    if name not in crcs:
        s = set()
        if name in zips:
            try:
                with zipfile.ZipFile(zips[name]) as z:
                    s = {format(i.CRC, "08x") for i in z.infolist()}
            except zipfile.BadZipFile:
                s = None
        crcs[name] = s
    return crcs[name]
for name in sorted(zips):
    g = games.get(name)
    if g is None:
        print("DESCONHECIDO", name, ""); continue
    have = set(zcrcs(name) or [])
    if zcrcs(name) is None:
        print("FALTA", name, "zip corrompido"); continue
    chain = [g.get("cloneof"), g.get("romof")]
    p = g.get("cloneof")
    if p and p in games and games[p].get("romof"): chain.append(games[p].get("romof"))
    for c in chain:
        if c: have |= set(zcrcs(c) or [])
    need = [r for r in g.iter("rom") if r.get("status") != "nodump" and r.get("crc")]
    miss = [r.get("name") for r in need if r.get("crc").lower() not in have]
    desc = g.findtext("description")
    if miss:
        print("FALTA", name, f"{len(miss)}/{len(need)} arquivos faltando ({desc}); pai/bios: {','.join(c for c in chain if c)}")
    else:
        print("OK", name, desc)
