#!/bin/bash
# Compila o re3 com os ajustes da Mali-450, a partir de uma pasta do re3 que VOCÊ já tem, e, com --deploy, instala no aparelho.
#   ./build-re3.sh PASTA_DO_RE3             só compila
#   ./build-re3.sh PASTA_DO_RE3 --deploy    compila e instala em /opt/btv9/re3/re3 (BTV9_HOST); guarda a anterior em re3.prev
#   ./build-re3.sh --rollback               volta à versão anterior no aparelho
# Este script não baixa o re3. A pasta tem de estar sem alterações e na versão descrita em patches/jogos/re3/LEIA-ME.md, com o
# vendor/librw dentro; ela não é modificada (a compilação usa uma cópia). Dados do jogo: docs/05-jogos-nativos.md.
# Para 30 fps, instale também o Mesa e o SDL2 do BTV9 (build-mesa.sh e build-sdl2.sh).
. "$(dirname "$0")/common.sh"
P="$HERE/patches/jogos/re3"
LIBRW="$HERE/patches/librw-mali450.patch"
SRC="$WORK/src/re3-btv9"
DEST=/opt/btv9/re3

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "[ -f $DEST/re3.prev ] && mv $DEST/re3.prev $DEST/re3 && echo 're3 anterior restaurado'"
  exit
fi

ORIG="${1:-}"
[ -d "$ORIG" ] || { echo "Uso: $0 PASTA_DO_RE3 [--deploy] | --rollback"; exit 1; }
# os patches não têm contexto: num arquivo diferente entrariam no lugar errado sem avisar
( cd "$ORIG" && sha256sum --quiet -c "$P/originais.sha256" ) ||
  { echo "A pasta não é a versão esperada, foi alterada ou está sem o vendor/librw (ver $P/LEIA-ME.md)"; exit 1; }

VERSAO=$(cat "$LIBRW" "$P/re3-ganchos.patch" "$P"/src/* | sha256sum | cut -d' ' -f1)
if [ "$(cat "$SRC/.btv9-versao" 2>/dev/null)" != "$VERSAO" ]; then
  # prepara numa pasta temporária: se um patch falhar, não sobra um fonte pela metade
  rm -rf "$SRC.novo" "$SRC" && mkdir "$SRC.novo"
  tar -C "$ORIG" --exclude=.git --exclude='./build*' -cf - . | tar -C "$SRC.novo" -xf -
  patch -d "$SRC.novo/vendor/librw" -s -p1 --no-backup-if-mismatch < "$LIBRW"
  patch -d "$SRC.novo" -s -p1 --no-backup-if-mismatch < "$P/re3-ganchos.patch"
  cp "$P"/src/* "$SRC.novo/src/extras/"
  # os .inc dos shaders são gerados aqui, a partir dos .vert já alterados
  for v in $(sed -n 's#^+++ b/src/extras/shaders/##p' "$P/re3-ganchos.patch"); do
    ( cd "$SRC.novo/src/extras/shaders" && sh makeinc_glsl.sh "$v" )
  done
  echo "$VERSAO" > "$SRC.novo/.btv9-versao"
  mv "$SRC.novo" "$SRC"
fi
need_docker
run_build btv9-build bash -c '
  set -e
  apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
    ninja-build libopenal-dev libmpg123-dev >/dev/null
  cd /work/src/re3-btv9
  cmake -S . -B build-btv9 -GNinja -DLIBRW_PLATFORM=GL3 -DLIBRW_GL3_GFXLIB=SDL2 -DLIBRW_FORCE_GLES=ON \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-mcpu=cortex-a53 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a53
  cmake --build build-btv9 -j"$(nproc)"
  strip -o build-btv9/re3.stripped build-btv9/src/re3
'
BIN="$SRC/build-btv9/re3.stripped"
echo "OK: $BIN"

if [ "${2:-}" = "--deploy" ]; then
  need_box
  ssh_box "mkdir -p $DEST"
  scp_box "$BIN" "$BTV9_HOST:$DEST/re3.novo"
  ssh_box "cd $DEST && chown root:root re3.novo && chmod 755 re3.novo && { ! ldd re3.novo | grep 'not found'; } &&
    { [ ! -f re3 ] || cp -a re3 re3.prev; } && mv re3.novo re3 && echo instalado"
fi
