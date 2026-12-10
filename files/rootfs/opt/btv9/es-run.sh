#!/bin/sh
# BTV9: inicia o EmulationStation usando o Mesa Lima/SDL2 otimizados quando instalados.
. /opt/btv9/gpu-env.sh
exec /opt/emulationstation/emulationstation "$@"
