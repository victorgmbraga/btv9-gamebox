#!/bin/sh
# Super Metroid (snesrev/sm, port nativo em C; build/build-snesrev.sh)
CFG="$HOME/.local/share/sm"
mkdir -p "$CFG/saves"
[ -f "$CFG/sm.ini" ] || cp /opt/btv9/sm/sm.ini "$CFG/sm.ini"
ln -sfn /media/JOGOS/nativos/sm/sm.smc "$CFG/sm.smc"
cd "$CFG"
# alfa opaco no scanout (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
exec /opt/btv9/sm/sm "$@"
