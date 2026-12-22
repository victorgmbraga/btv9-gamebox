#!/bin/bash
# Compila o Super Mario 64 (sm64ex) a partir do SEU dump do cartucho e, com --deploy, instala no aparelho.
#   ./build-sm64.sh caminho/do/rom.z64            só compila
#   ./build-sm64.sh caminho/do/rom.z64 --deploy   compila e instala em /opt/btv9/sm64/sm64
# O ROM tem de ser o americano (US), SHA-1 9bef1128717f958171a4afac3ed78ee2bb4e86ce.
# O binário leva os dados do jogo dentro: é só para uso próprio, não distribua.
# OpenGL 2.1 de desktop (não GLES2: no lima o MSAA do GLES2 não resolve as amostras). patches/jogos/sm64ex/sm64ex-btv9.patch
# tira o alfa da tela (imagem fantasma), desenha em 640x360 com MSAA 4x ampliado para a tela (BTV9_ALTURA e
# BTV9_MSAA mudam isso; 0 desliga), com alpha-to-coverage nas texturas recortadas e mipmaps (BTV9_MIPMAP=0
# desliga); placar, textos e menus da fase saem em resolução cheia; BTV9_FPS=1 mostra o FPS no log.
. "$(dirname "$0")/common.sh"
ROM="${1:-}"; [ -f "$ROM" ] || { echo "Uso: $0 rom-us.z64 [--deploy]"; exit 1; }
SHA=$(shasum -a 1 "$ROM" | cut -d' ' -f1)
[ "$SHA" = 9bef1128717f958171a4afac3ed78ee2bb4e86ce ] || { echo "ROM não é o SM64 US (SHA-1 $SHA)"; exit 1; }
SRC="$WORK/src/sm64ex"
if [ ! -d "$SRC" ]; then
  git clone -b nightly https://github.com/sm64pc/sm64ex.git "$SRC"
  git -C "$SRC" checkout -q d7ca2c0
  git -C "$SRC" apply "$HERE/patches/jogos/sm64ex/sm64ex-btv9.patch"
fi
cp "$ROM" "$SRC/baserom.us.z64"
need_docker
run_build btv9-build bash -c '
  cd /work/src/sm64ex
  make VERSION=us BETTERCAMERA=1 TEXTURE_FIX=1 EXTERNAL_DATA=0 \
       OPT_FLAGS="-march=armv8-a+crc -mtune=cortex-a53 -O2" -j"$(nproc)"
'
BIN="$SRC/build/us_pc/sm64.us.f3dex2e"
echo "OK: $BIN"

if [ "${2:-}" = "--deploy" ]; then
  need_box
  scp_box "$BIN" "$BTV9_HOST:/tmp/sm64"
  ssh_box "mkdir -p /opt/btv9/sm64 && [ -f /opt/btv9/sm64/sm64 ] && cp -a /opt/btv9/sm64/sm64 /opt/btv9/sm64/sm64.prev; install -m 755 /tmp/sm64 /opt/btv9/sm64/sm64 && rm /tmp/sm64 && echo instalado"
fi
