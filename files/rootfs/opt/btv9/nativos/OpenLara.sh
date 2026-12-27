#!/bin/sh
# OpenLara (motor aberto de Tomb Raider, SDL2 + OpenGL ES 2; build/build-openlara.sh). Dados da sua cópia do jogo no cartão,
# em nativos/openlara (outra pasta: passe-a como parâmetro). Salvamentos e opções em ~/.openlara.
. /opt/btv9/gpu-env.sh
# alfa opaco no scanout (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
cd "${1:-/media/JOGOS/nativos/openlara}" || exit 1
# só a fase de demonstração (sem o jogo completo): abre direto nela
if [ ! -d DATA ] && [ ! -d PSXDATA ] && [ ! -f level/1/GYM.PSX ] && [ -f level/1/LEVEL2.PSX ]; then
  exec /opt/btv9/openlara/OpenLara -l level/1/LEVEL2.PSX
fi
exec /opt/btv9/openlara/OpenLara
