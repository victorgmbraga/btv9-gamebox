#!/bin/sh
# BTV9: abre um jogo do ScummVM direto (sem a tela de jogos do ScummVM). Uso: scummvm.sh sky|queen|drascula|lure
case "$1" in
  sky) d=beneath-a-steel-sky;; queen) d=flight-of-the-amazon-queen;;
  drascula) d=drascula/en;; lure) d=lure-of-the-temptress/en;;
  *) echo "jogo desconhecido: $1" >&2; exit 1;;
esac
# alfa opaco no scanout (XR24, custo zero por quadro; evita a imagem fantasma do OSD do Amlogic)
. /opt/btv9/gpu-env.sh
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd "$HOME" && exec /usr/games/scummvm --fullscreen --gfx-mode=opengl --stretch-mode=fit --auto-detect --path="/usr/share/scummvm/$d"
