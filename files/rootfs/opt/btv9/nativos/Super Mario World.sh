#!/bin/sh
# Super Mario World (snesrev/smw, port nativo em C; build/build-snesrev.sh)
CFG="$HOME/.local/share/smw"
mkdir -p "$CFG/saves"
[ -f "$CFG/smw.ini" ] || cp /opt/btv9/smw/smw.ini "$CFG/smw.ini"
ln -sfn /opt/btv9/smw/smw_assets.dat "$CFG/smw_assets.dat"
cd "$CFG"
# alfa opaco no scanout (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
exec /opt/btv9/smw/smw "$@"
