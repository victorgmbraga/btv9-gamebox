#!/usr/bin/env python3
# Uso: sub.py ARQUIVO <<< JSON [[antigo, novo], ...]  — cada "antigo" precisa ocorrer exatamente 1 vez.
import sys, json
path = sys.argv[1]
pairs = json.load(sys.stdin)
s = open(path, encoding="utf-8").read()
for old, new in pairs:
    n = s.count(old)
    if n != 1:
        sys.exit(f"{path}: trecho encontrado {n}x (esperado 1):\n{old[:200]}")
    s = s.replace(old, new)
open(path, "w", encoding="utf-8").write(s)
print(f"{path}: {len(pairs)} alteração(ões)")
