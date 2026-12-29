#!/bin/sh
# Mario Party 1, 2 e 3 num jogo só (mario-party-trinity-recomp, com o vídeo em OpenGL ES 2: build/build-mptrinity.sh).
# ROMs americanas (.z64) em /media/JOGOS/nativos/marioparty. Partidas salvas e opções em ~/.config/mptrinity.
. /opt/btv9/gpu-env.sh
# alfa opaco no scanout (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
ROMS=/media/JOGOS/nativos/marioparty
for r in marioparty marioparty2 marioparty3; do [ -f "$ROMS/$r.us.z64" ] || exit 1; done
export COMBINED_MP1_ROM="$ROMS/marioparty.us.z64" COMBINED_MP2_ROM="$ROMS/marioparty2.us.z64"
export BTV9_DADOS="$HOME/.config/mptrinity"
mkdir -p "$BTV9_DADOS"
# o jogo guarda uma cópia da ROM do Mario Party 3 junto das partidas (e a regravaria a cada abertura): vai um atalho no lugar
ln -sf "$ROMS/marioparty3.us.z64" "$BTV9_DADOS/marioparty3.n64.us.1.0.z64"
cd /opt/btv9/mptrinity || exit 1
exec ./mptrinity --boot
