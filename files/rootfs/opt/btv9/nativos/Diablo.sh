#!/bin/sh
# Diablo 1 + Hellfire (DevilutionX, SDL2; build/build-diablo.sh).
. /opt/btv9/gpu-env.sh
# Dados (DIABDAT.MPQ + hellfire/hf*.mpq) em /media/JOGOS/nativos/diablo.
# Salvamentos e opções em ~/.local/share/devilutionx.
CFG="$HOME/.local/share/devilutionx"
mkdir -p "$CFG"
# alfa 255 na tela (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd /opt/btv9/devilutionx && exec ./devilutionx \
  --data-dir /media/JOGOS/nativos/diablo \
  --save-dir "$CFG" \
  --config-dir "$CFG" "$@"
