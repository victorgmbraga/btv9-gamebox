#!/bin/bash
# Compila o reVC com os ajustes da Mali-450, a partir de uma pasta do reVC que VOCÊ já tem, e, com --deploy, instala no aparelho.
#   ./build-revc.sh PASTA_DO_REVC             só compila
#   ./build-revc.sh PASTA_DO_REVC --deploy    compila e instala em /opt/btv9/revc/reVC (BTV9_HOST); guarda a anterior em reVC.prev
#   ./build-revc.sh --rollback                volta à versão anterior no aparelho
# Este script não baixa o reVC. A pasta tem de estar sem alterações e na versão descrita em patches/jogos/revc/LEIA-ME.md, com o
# vendor/librw dentro; ela não é modificada (a compilação usa uma cópia). Dados do jogo: docs/05-jogos-nativos.md.
# Para 30 fps, instale também o Mesa e o SDL2 do BTV9 (build-mesa.sh e build-sdl2.sh).
. "$(dirname "$0")/common.sh"
P="$HERE/patches/jogos/revc"
LIBRW="$HERE/patches/librw-mali450.patch"
SRC="$WORK/src/revc-btv9"
DEST=/opt/btv9/revc

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "[ -f $DEST/reVC.prev ] && mv $DEST/reVC.prev $DEST/reVC && echo 'reVC anterior restaurado'"
  exit
fi

ORIG="${1:-}"
[ -d "$ORIG" ] || { echo "Uso: $0 PASTA_DO_REVC [--deploy] | --rollback"; exit 1; }
# os patches não têm contexto: num arquivo diferente entrariam no lugar errado sem avisar
( cd "$ORIG" && sha256sum --quiet -c "$P/originais.sha256" ) ||
  { echo "A pasta não é a versão esperada, foi alterada ou está sem o vendor/librw (ver $P/LEIA-ME.md)"; exit 1; }

VERSAO=$(cat "$LIBRW" "$P/revc-ganchos.patch" "$P"/src/* | sha256sum | cut -d' ' -f1)
if [ "$(cat "$SRC/.btv9-versao" 2>/dev/null)" != "$VERSAO" ]; then
  # prepara numa pasta temporária: se um patch falhar, não sobra um fonte pela metade
  rm -rf "$SRC.novo" "$SRC" && mkdir "$SRC.novo"
  tar -C "$ORIG" --exclude=.git --exclude='./build*' -cf - . | tar -C "$SRC.novo" -xf -
  patch -d "$SRC.novo/vendor/librw" -s -p1 --no-backup-if-mismatch < "$LIBRW"
  patch -d "$SRC.novo" -s -p1 --no-backup-if-mismatch < "$P/revc-ganchos.patch"
  cp "$P"/src/* "$SRC.novo/src/extras/"
  # os .inc dos shaders são gerados aqui, a partir dos .vert já alterados
  for v in $(sed -n 's#^+++ b/src/extras/shaders/##p' "$P/revc-ganchos.patch"); do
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
  cd /work/src/revc-btv9
  cmake -S . -B build-btv9 -GNinja -DLIBRW_PLATFORM=GL3 -DLIBRW_GL3_GFXLIB=SDL2 -DLIBRW_FORCE_GLES=ON \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-mcpu=cortex-a53 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a53
  cmake --build build-btv9 -j"$(nproc)"
  strip -o build-btv9/reVC.stripped build-btv9/src/reVC
'
BIN="$SRC/build-btv9/reVC.stripped"
echo "OK: $BIN"

if [ "${2:-}" = "--deploy" ]; then
  need_box
  ssh_box "mkdir -p $DEST"
  scp_box "$BIN" "$BTV9_HOST:$DEST/reVC.novo"
  ssh_box "cd $DEST && chown root:root reVC.novo && chmod 755 reVC.novo && { ! ldd reVC.novo | grep 'not found'; } &&
    { [ ! -f reVC ] || cp -a reVC reVC.prev; } && mv reVC.novo reVC && echo instalado"
fi
