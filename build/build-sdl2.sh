#!/bin/bash
# Compila o SDL2 2.32.4 com o escalonador KMS em hardware (patches/sdl2-2.32.4-kms-scaler.patch) e -mcpu=cortex-a53.
# Com --deploy, instala em /opt/btv9/sdl2 (usado automaticamente pelos lançadores via /opt/btv9/gpu-env.sh).
#   ./build-sdl2.sh            só compila (resultado em work/build/sdl2/)
#   ./build-sdl2.sh --deploy   compila e instala no aparelho (BTV9_HOST)
#   ./build-sdl2.sh --rollback volta a versão anterior (ou remove e volta ao SDL2 do Debian)
. "$(dirname "$0")/common.sh"
DEST=/opt/btv9/sdl2
OUT="$WORK/build/sdl2"

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "if [ -d $DEST.prev ]; then rm -rf $DEST && mv $DEST.prev $DEST && echo 'SDL2 anterior restaurado'; else rm -rf $DEST && echo 'SDL2 local removido (voltou ao do Debian)'; fi"
  exit
fi

mkdir -p "$OUT" "$WORK/src/sdl2-build"
cp "$HERE/patches/sdl2-2.32.4-kms-scaler.patch" "$WORK/src/sdl2-build/kms-scaler.patch"

need_docker
run_build btv9-build bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive
  sed -i "s/^Types: deb$/Types: deb deb-src/" /etc/apt/sources.list.d/debian.sources
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends \
    dpkg-dev ninja-build libdrm-dev libgbm-dev libegl-dev libgles-dev libgl-dev \
    libasound2-dev libudev-dev libdbus-1-dev libwayland-dev libxkbcommon-dev wayland-protocols >/dev/null
  cd /work/src/sdl2-build
  if [ ! -d src ]; then
    apt-get source -q libsdl2
    SRC_DIR=$(find . -maxdepth 1 -type d -name "libsdl2-*" | head -1)
    mv "$SRC_DIR" src
    patch -d src -p1 < /work/src/sdl2-build/kms-scaler.patch
  fi
  rm -rf build
  cmake -S src -B build -GNinja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="-O2 -mcpu=cortex-a53" \
    -DSDL_KMSDRM=ON -DSDL_KMSDRM_SHARED=OFF -DSDL_OPENGLES=ON -DSDL_OPENGL=ON \
    -DSDL_WAYLAND=ON -DSDL_X11=OFF -DSDL_ALSA=ON -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF \
    -DSDL_STATIC=OFF -DSDL_TEST=OFF
  cmake --build build -j"$(nproc)"
  rm -rf /work/build/sdl2/*
  cp -a build/libSDL2-2.0.so* /work/build/sdl2/
  strip --strip-unneeded /work/build/sdl2/libSDL2-2.0.so.*
'
echo "OK: $OUT"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  tar -C "$OUT" -czf - . | ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xzf - --no-same-owner -C $DEST.novo &&
    { ! ldd $DEST.novo/libSDL2-2.0.so.0 | grep 'not found'; } &&
    rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado em $DEST"
fi
