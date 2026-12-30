#!/bin/sh
# Perfect Dark (perfect_dark, port nativo OpenGL 2.1 / GLSL 1.20 para a Mali-450; build/build-perfectdark.sh)
. /opt/btv9/gpu-env.sh
CFG="$HOME/.local/share/perfectdark"
mkdir -p "$CFG"
[ -f "$CFG/pd.ini" ] || cp /opt/btv9/perfectdark/pd.ini "$CFG/pd.ini"
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
exec /opt/btv9/perfectdark/pd.arm64 --basedir /media/JOGOS/nativos/perfectdark --savedir "$CFG" "$@"
