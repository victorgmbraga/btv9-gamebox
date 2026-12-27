#!/bin/sh
# Need for Speed Underground 2 (VitaU2 sobre uma camada GLES2/SDL2 própria; build/build-vitau2.sh). Dados em /media/JOGOS/nativos/nfsu2/data;
# "ux0:data", na pasta do programa, é um atalho para lá. Perfis salvos em data/NFSU2PORT/save.
. /opt/btv9/gpu-env.sh
# alfa opaco no scanout (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
# 540p com trava em 30 quadros/s (um a cada duas atualizações da TV). BTV9_LOCK=0 tira a trava
export BTV9_RENDER="${BTV9_RENDER:-960x540}" BTV9_LOCK="${BTV9_LOCK:-30}"
[ -d /media/JOGOS/nativos/nfsu2/data/nfsu2 ] || exit 1
cd /opt/btv9/nfsu2 || exit 1
exec ./nfsu2-vita
