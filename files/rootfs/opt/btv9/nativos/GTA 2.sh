#!/bin/sh
# GTA 2 (motor gta2_re nativo, SDL2 + OpenGL ES 2; build/build-gta2.sh). Dados do instalador gratuito de 2004 no cartão,
# salvamentos e opções em ~/.local/share/gta2. Sair: Start, depois A duas vezes (ou segurar o botão Xbox).
# botões no padrão Xbox (A embaixo, B à direita): sem o PortMaster, o jogo supõe o da Nintendo
. /opt/btv9/gpu-env.sh
export GTA2_FACE_BUTTONS=xbox
export GTA2_DATA_DIR=/media/JOGOS/nativos/gta2 GTA2_SAVE_DIR="$HOME/.local/share/gta2/saves" GTA2_CONF_DIR="$HOME/.local/share/gta2/conf"
# alfa opaco no scanout (XR24, custo zero por quadro; evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd /opt/btv9/gta2 && exec ./gta2.aarch64
