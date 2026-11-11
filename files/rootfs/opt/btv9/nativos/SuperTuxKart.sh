#!/bin/sh
# gráficos no mínimo (config.xml): com texturas normais a pista não cabe na memória
export LANGUAGE=pt_BR
# alfa 255 na tela (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd "$HOME" && exec /usr/games/supertuxkart --fullscreen --screensize=1280x720
