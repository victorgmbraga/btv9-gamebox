#!/bin/bash
# Compila o Mesa 25.0.7 (driver Lima para Mali-450) com as otimizações do BTV9 (patches/mesa-25.0.7-lima-btv9.patch)
# e, com --deploy, instala em /opt/btv9/mesa (carregado automaticamente pelos lançadores via /opt/btv9/gpu-env.sh).
#   ./build-mesa.sh            só compila (resultado em work/build/mesa/)
#   ./build-mesa.sh --deploy   compila e instala no aparelho (BTV9_HOST)
#   ./build-mesa.sh --rollback volta a versão anterior no aparelho (ou apaga se era a primeira)
# Compilação cruzada x86_64 -> aarch64 num Debian 13 (muito mais rápida que sob qemu). Inclui OpenGL 2.1,
# OpenGL ES 2.0, GBM e Wayland (cobre jogos nativos, RetroArch, ES, Kodi e CatTube/cage).
. "$(dirname "$0")/common.sh"
DEST=/opt/btv9/mesa
OUT="$WORK/build/mesa"

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "if [ -d $DEST.prev ]; then rm -rf $DEST && mv $DEST.prev $DEST && echo 'Mesa anterior restaurado'; else rm -rf $DEST && echo 'Mesa local removido (voltou ao do Debian)'; fi"
  exit
fi

mkdir -p "$OUT" "$WORK/src/mesa"
cp "$HERE/mesa-cross-arm64.txt" "$WORK/src/mesa/cross-arm64.txt"
cp "$HERE/patches/mesa-25.0.7-lima-btv9.patch" "$WORK/src/mesa/lima-btv9.patch"

if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
docker run --platform linux/amd64 --rm -v "$WORK:/work" docker.io/library/debian:trixie bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive
  sed -i "s/^Types: deb$/Types: deb deb-src/" /etc/apt/sources.list.d/debian.sources
  dpkg --add-architecture arm64
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends \
    ca-certificates dpkg-dev meson ninja-build pkg-config python3 python3-mako python3-yaml \
    flex bison glslang-tools wayland-protocols libwayland-bin \
    crossbuild-essential-arm64 \
    libdrm-dev:arm64 libexpat1-dev:arm64 zlib1g-dev:arm64 libzstd-dev:arm64 \
    libglvnd-dev:arm64 libwayland-dev:arm64 libwayland-egl-backend-dev:arm64 >/dev/null
  cd /work/src/mesa
  if [ ! -d mesa-25.0.7 ]; then
    apt-get source -q mesa
    SRC_DIR=$(find . -maxdepth 1 -type d -name "mesa-*" | head -1)
    [ "$SRC_DIR" = "./mesa-25.0.7" ] || mv "$SRC_DIR" mesa-25.0.7
    patch -d mesa-25.0.7 -p1 < /work/src/mesa/lima-btv9.patch
  fi
  rm -rf build-sys stage
  meson setup build-sys mesa-25.0.7 --cross-file /work/src/mesa/cross-arm64.txt \
    --prefix=/usr --libdir=lib/aarch64-linux-gnu \
    --buildtype=release -Db_ndebug=true \
    -Dc_args="-mcpu=cortex-a53" -Dcpp_args="-mcpu=cortex-a53" \
    -Dplatforms=wayland -Degl=enabled -Dgbm=enabled -Dglvnd=enabled -Dglx=disabled \
    -Dgles1=disabled -Dgles2=enabled -Dopengl=true \
    -Dgallium-drivers=lima -Dvulkan-drivers= -Dllvm=disabled -Dshared-glapi=enabled \
    -Dgallium-va=disabled -Dgallium-vdpau=disabled -Dgallium-xa=disabled \
    -Dgallium-extra-hud=true -Dvideo-codecs= -Dosmesa=false -Dtools= \
    -Dbuild-tests=false -Dvalgrind=disabled -Dlmsensors=disabled -Dlibunwind=disabled -Dteflon=false
  ninja -C build-sys -j"$(nproc)"
  DESTDIR=/work/src/mesa/stage ninja -C build-sys install >/dev/null
  rm -rf /work/build/mesa/*
  mkdir -p /work/build/mesa/gbm
  cp -a stage/usr/lib/aarch64-linux-gnu/libEGL_mesa.so* \
        stage/usr/lib/aarch64-linux-gnu/libgbm.so* \
        stage/usr/lib/aarch64-linux-gnu/libgallium-*.so* \
        /work/build/mesa/
  cp -a stage/usr/lib/aarch64-linux-gnu/libglapi.so* /work/build/mesa/ 2>/dev/null || true
  cp -a stage/usr/lib/aarch64-linux-gnu/gbm/dri_gbm.so /work/build/mesa/gbm/
  aarch64-linux-gnu-strip --strip-unneeded /work/build/mesa/*.so* /work/build/mesa/gbm/*.so 2>/dev/null || true
'
echo "OK: $OUT"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  tar -C "$OUT" -czf - . | ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xzf - --no-same-owner -C $DEST.novo &&
    { ! LD_LIBRARY_PATH=$DEST.novo ldd $DEST.novo/libEGL_mesa.so.0 $DEST.novo/libgbm.so.1 $DEST.novo/gbm/dri_gbm.so | grep 'not found'; } &&
    rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado em $DEST"
fi
