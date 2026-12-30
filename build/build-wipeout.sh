#!/bin/bash
# Compila o WipEout (wipeout-rewrite, SDL2 e OpenGL ES 2) e, com --deploy, instala em /opt/btv9/wipeout.
#   ./build-wipeout.sh            só compila (resultado em work/build/wipeout/)
#   ./build-wipeout.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# Os dados saem da SUA cópia do jogo: ver docs/05-jogos-nativos.md. Compilação cruzada x86_64 -> ARM64 (segundos).
# O projeto não tem licença: aqui só vão o endereço dele e os ajustes, em patches/jogos/wipeout. GL/glew.h faz o papel do
# GLEW, que não existe no OpenGL ES, e wipeout-btv9.patch aceita os dados só do PlayStation.
. "$(dirname "$0")/common.sh"
COMMIT=b425ecb3b3250e4fdcb4462b72c3fb9679a1eb59
AJUSTES="$HERE/patches/jogos/wipeout"
SRC="$WORK/src/wipeout-rewrite"
OUT="$WORK/build/wipeout"
DEST=/opt/btv9/wipeout
baixar "$SRC" https://github.com/phoboslab/wipeout-rewrite.git "$COMMIT"
git -C "$SRC" checkout -q -f . && git -C "$SRC" apply --unidiff-zero "$AJUSTES/wipeout-btv9.patch"
mkdir -p "$OUT"
cruzado -v "$AJUSTES:/ajustes:ro" -w /work/src/wipeout-rewrite btv9-cruzado bash -c '
  rm -rf build/obj wipegame
  make -s -j"$(nproc)" sdl CC=aarch64-linux-gnu-gcc GL_VERSION=GLES2 L_FLAGS="-lm -lGLESv2 -s" \
    USER_CFLAGS="-w -DNDEBUG -mcpu=cortex-a53 -I/ajustes"
  mv wipegame /work/build/wipeout/'
echo "OK: $OUT/wipegame"

if [ "${1:-}" = "--deploy" ]; then
  instalar "$OUT/wipegame" "$DEST"
  # o programa procura a pasta "wipeout" ao lado dele; os dados ficam no cartão
  ssh_box "[ -e $DEST/wipeout ] || ln -s /media/JOGOS/nativos/wipeout/wipeout $DEST/wipeout"
fi
