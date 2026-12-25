#!/bin/sh
# reVC para a Mali-450 (build/build-revc.sh). Dados da sua cópia do jogo no cartão, em nativos/revc.
. /opt/btv9/gpu-env.sh
# alfa opaco no scanout (XR24, custo zero por quadro; evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
# Desenha em 640x360. Com o SDL2 do BTV9, quem amplia é o controlador de vídeo; sem ele, a GPU (mais lento).
if [ -f /opt/btv9/sdl2/libSDL2-2.0.so.0 ]; then
  export BTV9_ALTURA="${BTV9_ALTURA:-0}" BTV9_KMS_HEIGHT="${BTV9_KMS_HEIGHT:-360}"
else
  export BTV9_ALTURA="${BTV9_ALTURA:-360}"
fi
cd /media/JOGOS/nativos/revc || exit 1
# O analógico não volta exatamente ao centro (até ~3%); com zona morta 0 o personagem anda sozinho.
# Força 0,15 a cada abertura, porque o menu do jogo pode regravar o valor antigo.
sed -i -E "s/^(Left|Right)StickDeadzone=0(\.0*)?$/\1StickDeadzone=0.150000/" reVC.ini 2>/dev/null
exec /opt/btv9/revc/reVC
