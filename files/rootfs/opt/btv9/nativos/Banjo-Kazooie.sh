#!/bin/sh
# Banjo-Kazooie (Lighthouse, renderizador adaptado para OpenGL 2.1). Dados, saves e opções em ~/.local/share/lighthouse
export SHIP_HOME="$HOME/.local/share/lighthouse"
# alfa 255 na tela (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd /opt/btv9/lighthouse && exec ./Lighthouse
