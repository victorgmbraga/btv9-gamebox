#!/bin/bash
# Compila o Mario Party Trinity (Mario Party 1, 2 e 3 recompilados num programa só) para o BTV9 e, com --deploy, instala em
# /opt/btv9/mptrinity.
#   ./build-mptrinity.sh PASTA              só compila (resultado em work/build/mptrinity/; ~20 min na primeira vez, com ~3 GB de download)
#   ./build-mptrinity.sh PASTA --deploy     compila e instala no aparelho (BTV9_HOST)
# PASTA: onde estão as SUAS três ROMs americanas, com qualquer nome (.z64, 32 MB cada). O código dos jogos sai delas durante a
# compilação: o programa pronto é só para uso próprio e não pode ser distribuído.
# O projeto original pede Vulkan. Aqui build/mptrinity/ troca o vídeo (RT64) e a tela inicial (RmlUi) por uma camada em OpenGL
# ES 2, que usa o plugin glide64mk2 do mupen64plus. Guia: docs/05-jogos-nativos.md
# Licença: o Mario Party Trinity é GPL-3.0, e build/mptrinity/ também (o resto do repositório é MIT).
. "$(dirname "$0")/common.sh"
TRINITY=ecd7720b9987e9c97d9a7115b7cd9c449773099a        # v0.2.30
GLIDE64=8eef889c106c24322c4fa4b681b0a91858549846
M64P=b0d68c20f49b8f833afa21450e0e8874c87c13c4            # mupen64plus-core: só os cabeçalhos dos plugins
SRC="$WORK/src/mptrinity"
GLI="$WORK/src/mupen64plus-video-glide64mk2"
OUT="$WORK/build/mptrinity"
DEST=/opt/btv9/mptrinity
ROMS="$(cd "${1:?uso: build-mptrinity.sh PASTA-DAS-ROMS [--deploy]}" && pwd)"

baixa() {  # pasta endereço commit
  [ "$(git -C "$1" rev-parse HEAD 2>/dev/null)" = "$3" ] && return
  git init -q "$1"
  git -C "$1" fetch -q --depth 1 "$2" "$3"
  git -C "$1" checkout -q --detach FETCH_HEAD
}
baixa "$SRC" https://github.com/n64hub/mario-party-trinity-recomp.git "$TRINITY"
if [ "$(cat "$SRC/.btv9-pronto" 2>/dev/null)" != "$TRINITY" ]; then
  # A montagem aplica patches dentro dos subprojetos: ao trocar de versão eles voltam ao original (as ROMs ficam)
  git -C "$SRC" submodule foreach -q --recursive 'git reset -q --hard && git clean -qfd'
  # ~3 GB na primeira vez; de novo se a rede cair no meio
  for i in 1 2 3 4; do git -C "$SRC" submodule update -q --init --recursive --depth 1 --jobs 4 && break; [ $i -lt 4 ] || exit 1; done
  echo "$TRINITY" > "$SRC/.btv9-pronto"
fi
baixa "$WORK/src/mupen64plus-core-api" https://github.com/mupen64plus/mupen64plus-core.git "$M64P"
baixa "$GLI" https://github.com/mupen64plus/mupen64plus-video-glide64mk2.git "$GLIDE64"
PATCH="$HERE/patches/jogos/mptrinity/glide64mk2-btv9.patch"
if ! cmp -s "$PATCH" "$GLI/.btv9.patch"; then
  git -C "$GLI" checkout -q -f && git -C "$GLI" clean -qfd src
  git -C "$GLI" apply "$PATCH"
  cp "$PATCH" "$GLI/.btv9.patch"
fi

# As ROMs, reconhecidas pelo conteúdo, nos nomes que o projeto espera
rom() {  # sha1 projeto nome
  local f
  [ -f "$SRC/lib/$2/roms/$3.us.z64" ] && return
  f=$(cd "$ROMS" && find . -maxdepth 1 -type f -size 32768k -exec sha1sum {} + | sed -n "s/^$1  //p" | head -1)
  [ -n "$f" ] || { echo "Não achei em $ROMS a ROM americana (.z64) de $3 (SHA-1 $1)"; exit 1; }
  mkdir -p "$SRC/lib/$2/roms" && cp "$ROMS/$f" "$SRC/lib/$2/roms/$3.us.z64"
}
rom 1159bd56730094bfc71be30113e1cfc8bacf34f3 mario-party-recomp marioparty
rom 166eda1c05670d337e2c3f15a5db528ae1e5d6e3 mario-party-2-recomp marioparty2
rom 6beb80ff822b96bcf85dcdb512e8b2b7969d8259 mario-party-3-recomp marioparty3

if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
docker image inspect mptrinity-arm >/dev/null 2>&1 ||
  docker build --platform linux/amd64 -t mptrinity-arm -f "$HERE/docker/mptrinity.Dockerfile" "$HERE/docker"
mkdir -p "$OUT" "$WORK/ccache-mptrinity"
caixa() {
  docker run --rm --platform linux/amd64 -v "$WORK:/work" -v "$HERE/mptrinity:/btv9:ro" -e CCACHE_DIR=/work/ccache-mptrinity \
    -e PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig "$@"
}
API=/work/src/mupen64plus-core-api/src/api
caixa -w /work/src/mupen64plus-video-glide64mk2/projects/unix mptrinity-arm make -j"$(nproc)" all \
  HOST_CPU=aarch64 CROSS_COMPILE=aarch64-linux-gnu- PKG_CONFIG=pkg-config SDL_CFLAGS="-I/usr/include/SDL2 -D_REENTRANT" SDL_LDLIBS=-lSDL2 \
  USE_GLES=1 HIRES=0 TEXTURE_FILTER=0 APIDIR=$API OPTFLAGS="-O2 -mcpu=cortex-a53 -fsigned-char" > "$OUT/plugin.log" 2>&1 ||
  { grep -E "rror|\*\*\*" "$OUT/plugin.log" | head -20; exit 1; }
caixa -w /work/src/mptrinity mptrinity-arm bash /btv9/trinity.sh arm /btv9 $API
caixa -w /work mptrinity-arm llvm-strip -o /work/build/mptrinity/mptrinity src/mptrinity/build/arm/MarioPartyTrinityRecompiled
cp "$GLI"/projects/unix/mupen64plus-video-glide64mk2.so "$GLI/data/Glide64mk2.ini" "$HERE/mptrinity/video.cfg" \
  "$SRC/lib/mario-party-3-recomp/recompcontrollerdb.txt" "$OUT/"
echo "OK: $OUT/mptrinity"

if [ "${2:-}" = "--deploy" ]; then
  need_box
  ssh_box "mkdir -p /tmp/mptrinity"
  F="mptrinity mupen64plus-video-glide64mk2.so Glide64mk2.ini video.cfg recompcontrollerdb.txt"
  (cd "$OUT" && scp_box $F "$BTV9_HOST:/tmp/mptrinity/")
  ssh_box "set -e; cd /tmp/mptrinity; if ldd ./mptrinity ./*.so | grep 'not found'; then exit 1; fi; mkdir -p $DEST
    for f in $F; do [ ! -f $DEST/\$f ] || cp -a $DEST/\$f $DEST/\$f.prev; install -m 644 \$f $DEST/.novo; mv $DEST/.novo $DEST/\$f; done
    chmod 755 $DEST/mptrinity; rm -r /tmp/mptrinity; echo instalado"
fi
