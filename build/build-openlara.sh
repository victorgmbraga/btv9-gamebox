#!/bin/bash
# Compila o OpenLara (motor aberto de Tomb Raider 1, 2 e 3; SDL2 e OpenGL ES 2) e, com --deploy, instala em /opt/btv9/openlara.
#   ./build-openlara.sh            só compila (resultado em work/build/openlara/)
#   ./build-openlara.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# Os dados saem da SUA cópia do jogo: ver docs/05-jogos-nativos.md. Compilação cruzada x86_64 -> ARM64 (~30 s).
# patches/jogos/openlara/openlara-btv9.patch: partes do corpo desenhadas em separado (o índice de osso variável não cabe
# nas 512 instruções da Mali-450: 0,9 -> 60 quadros/s), qualidade padrão para 60 quadros/s em 720p, limites no que a GPU não
# faz (água HIGH/MEDIUM, sombras HIGH) e gatilhos LT/RT do controle.
. "$(dirname "$0")/common.sh"
COMMIT=ccfe2502f32e33a4b85c2e6bf5a830714065322e
SRC="$WORK/src/openlara"
OUT="$WORK/build/openlara"
DEST=/opt/btv9/openlara
if [ ! -d "$SRC/.git" ]; then
  git init -q "$SRC"
  git -C "$SRC" fetch -q --depth 1 https://github.com/XProger/OpenLara.git "$COMMIT"
  git -C "$SRC" checkout -q --detach FETCH_HEAD
  git -C "$SRC" apply "$HERE/patches/jogos/openlara/openlara-btv9.patch"
fi
mkdir -p "$OUT"
if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
docker image inspect btv9-openlara >/dev/null 2>&1 ||
  docker build --platform linux/amd64 -t btv9-openlara -f "$HERE/docker/openlara.Dockerfile" "$HERE/docker"
docker run --platform linux/amd64 --rm -v "$WORK:/work" -w /work/src/openlara/src/platform/sdl2 btv9-openlara \
  aarch64-linux-gnu-g++ -DBTV9 -DSDL2_GLES -D_GAPI_GLES2 -D__SDL2__ -DNDEBUG -D_REENTRANT -I/usr/include/SDL2 -I../../ \
    -std=c++11 -O3 -mcpu=cortex-a53 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -Wl,--gc-sections -w -s \
    main.cpp ../../libs/stb_vorbis/stb_vorbis.c ../../libs/minimp3/minimp3.cpp ../../libs/tinf/tinflate.c \
    -o /work/build/openlara/OpenLara -lSDL2 -lGLESv2 -lm -lpthread
echo "OK: $OUT/OpenLara"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  scp_box "$OUT/OpenLara" "$BTV9_HOST:/tmp/OpenLara"
  ssh_box "mkdir -p $DEST && { [ ! -f $DEST/OpenLara ] || cp -a $DEST/OpenLara $DEST/OpenLara.prev; } &&
    { ! ldd /tmp/OpenLara | grep 'not found'; } && install -m 755 /tmp/OpenLara $DEST/OpenLara && rm /tmp/OpenLara && echo instalado"
fi
