#!/bin/sh
# The Legend of Zelda: A Link to the Past (zelda3, 16:9 widescreen nativo; build/build-snesrev.sh)
CFG="$HOME/.local/share/zelda3"
mkdir -p "$CFG/saves"
[ -f "$CFG/zelda3.ini" ] || cp /opt/btv9/zelda3/zelda3.ini "$CFG/zelda3.ini"
ln -sfn /opt/btv9/zelda3/zelda3_assets.dat "$CFG/zelda3_assets.dat"
cd "$CFG"
# alfa opaco no scanout (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
exec /opt/btv9/zelda3/zelda3 "$@"
