#!/bin/bash
# Compila o mupen64plus (Nintendo 64) para o BTV9 e, com --deploy, instala em /opt/btv9/mupen64plus.
#   ./build-mupen64plus.sh            só compila
#   ./build-mupen64plus.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# Escolhas para a Mali-450 (só GLES 2.0 / OpenGL 2.1) e a CPU A53: core com o recompilador dinâmico novo
# (ARM64), vídeo Rice em GLES2 (o GLideN64 exige GLES 3), RSP em HLE, áudio e controle por SDL2, sem Vulkan.
. "$(dirname "$0")/common.sh"
VER=2.6.0
SRC="$WORK/src/mupen64plus"
DEST=/opt/btv9/mupen64plus
mkdir -p "$SRC"
for m in core rsp-hle video-rice audio-sdl input-sdl ui-console; do
  [ -d "$SRC/mupen64plus-$m" ] && continue
  git clone -q -b "$VER" --depth 1 "https://github.com/mupen64plus/mupen64plus-$m.git" "$SRC/mupen64plus-$m"
  # patches/mupen64plus-video-rice-btv9.patch: imagem 4:3 centralizada na TV 16:9 (o Rice esticava)
  [ -f "$HERE/patches/mupen64plus-$m-btv9.patch" ] && git -C "$SRC/mupen64plus-$m" apply "$HERE/patches/mupen64plus-$m-btv9.patch"
done
need_docker
docker image inspect btv9-mupen64plus >/dev/null 2>&1 || docker build --platform linux/arm64 -t btv9-mupen64plus -f "$HERE/docker/mupen64plus.Dockerfile" "$HERE/docker"
run_build btv9-mupen64plus bash -c '
  set -e
  cd /work/src/mupen64plus
  rm -rf stage
  O=("OPTFLAGS=-O2 -mcpu=cortex-a53" "PREFIX='"$DEST"'" "DESTDIR=/work/src/mupen64plus/stage" -j"$(nproc)")
  make -C mupen64plus-core/projects/unix       all install "${O[@]}" NEW_DYNAREC=1 USE_GLES=1 VULKAN=0
  make -C mupen64plus-rsp-hle/projects/unix    all install "${O[@]}"
  make -C mupen64plus-video-rice/projects/unix all install "${O[@]}" USE_GLES=1
  make -C mupen64plus-audio-sdl/projects/unix  all install "${O[@]}"
  make -C mupen64plus-input-sdl/projects/unix  all install "${O[@]}"
  make -C mupen64plus-ui-console/projects/unix all install "${O[@]}"
  find stage -type f | sort
'
echo "OK: $SRC/stage$DEST"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  tar -C "$SRC/stage$DEST" -czf - . | ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xzf - -C $DEST.novo &&
    ldd $DEST.novo/bin/mupen64plus $DEST.novo/lib/*.so* $DEST.novo/lib/mupen64plus/*.so | grep 'not found' && { echo 'faltam bibliotecas'; exit 1; }
    rm -rf $DEST.prev; [ -d $DEST ] && mv $DEST $DEST.prev; mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado"
fi
