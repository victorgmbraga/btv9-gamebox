#!/bin/sh
# WipEout (wipeout-rewrite, port nativo SDL2 + GLES 2.0; build/build-wipeout.sh). Dados da sua cópia do jogo no cartão, em nativos/wipeout.
. /opt/btv9/gpu-env.sh
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd /opt/btv9/wipeout
exec /opt/btv9/wipeout/wipegame "$@"
