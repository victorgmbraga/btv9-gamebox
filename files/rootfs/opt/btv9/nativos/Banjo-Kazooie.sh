#!/bin/sh
# Banjo-Kazooie (Lighthouse, renderizador adaptado para OpenGL 2.1). Dados, saves e opções em ~/.local/share/lighthouse
. /opt/btv9/gpu-env.sh
export SHIP_HOME="$HOME/.local/share/lighthouse"
# alfa opaco no scanout (XR24, custo zero por quadro; evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd /opt/btv9/lighthouse && exec ./Lighthouse
