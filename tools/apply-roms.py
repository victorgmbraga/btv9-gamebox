#!/usr/bin/env python3
# BTV9: executa o plano do plan-roms.py no cartão (cópia idempotente: pula arquivo de mesmo tamanho).
# uso: apply-roms.py PLANDIR DESTINO
import os, sys, shutil, zipfile, html
P, DST = sys.argv[1], sys.argv[2]
done = skipped = 0
for line in open(f"{P}/plan.tsv"):
    src, dst = line.rstrip("\n").split("\t")
    kind = dst.split("#")[1] if "#" in dst else ""
    if not all(os.path.exists(x) for x in src.split("|")):
        print("origem não existe mais, pulado:", src, flush=True); continue
    dst = os.path.join(DST, dst.split("#")[0])
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if kind == "m3u":
        # caminhos absolutos do aparelho antigo -> relativos à pasta psx
        lines = [l.strip() for l in open(src, encoding="utf-8") if l.strip()]
        out = "".join(".multidisco/" + os.path.basename(l) + "\n" for l in lines)
        for l in lines: assert os.path.exists(os.path.join(DST, "psx/.multidisco", os.path.basename(l))), l
        open(dst, "w").write(out); done += 1; continue
    if kind == "merge":
        if os.path.exists(dst): skipped += 1; continue
        tmp = dst + ".tmp"; names = set()
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as zo:
            for s in src.split("|"):
                with zipfile.ZipFile(s) as zi:
                    for i in zi.infolist():
                        if i.filename not in names:
                            names.add(i.filename); zo.writestr(i, zi.read(i))
        os.replace(tmp, dst); done += 1; continue
    if os.path.exists(dst) and os.path.getsize(dst) == os.path.getsize(src): skipped += 1; continue
    tmp = dst + ".tmp"; shutil.copyfile(src, tmp); os.replace(tmp, dst); done += 1
    if done % 100 == 0: print(f"{done} copiados...", flush=True)
# nomes dos jogos de arcade para o EmulationStation
for sysname in ("arcade", "mame"):
    rows = [l.rstrip("\n").split("\t") for l in open(f"{P}/names-{sysname}.tsv")]
    with open(os.path.join(DST, sysname, "gamelist.xml"), "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0"?>\n<gameList>\n')
        for z, name in rows:
            f.write(f"\t<game>\n\t\t<path>./{html.escape(z)}.zip</path>\n\t\t<name>{html.escape(name)}</name>\n\t</game>\n")
        f.write("</gameList>\n")
print(f"fim: {done} copiados, {skipped} já existiam")
