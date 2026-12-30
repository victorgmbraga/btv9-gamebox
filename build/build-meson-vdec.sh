#!/bin/bash
# Compila o módulo do decodificador de vídeo (meson-vdec) do kernel em uso, com duas correções: a corrida que deixava vídeos
# sem imagem e o HEVC que travava depois de um salto. Com --deploy instala em updates/, sem tocar no módulo original.
#   BTV9_HOST=root@IP ./build-meson-vdec.sh [--deploy]
# Desfazer no aparelho: rm /lib/modules/6.12.118-ophub/updates/meson-vdec.ko && depmod 6.12.118-ophub
# Trocar de kernel exige recompilar: ajuste KVER e COMMIT (commit do unifreq/linux-6.12.y usado no kernel).
. "$(dirname "$0")/common.sh"
KVER=6.12.118-ophub
COMMIT=2dc77f28e3882f9ce95507e7b112e2f99423cb95
TC=arm-gnu-toolchain-15.3.rel2-aarch64-aarch64-none-linux-gnu
SRC="$WORK/src/linux-${KVER%-ophub}"
need_box
mkdir -p "$WORK/cache"
if [ ! -f "$SRC/Makefile" ]; then
  mkdir -p "$SRC"
  curl -fsSL "https://codeload.github.com/unifreq/linux-6.12.y/tar.gz/$COMMIT" | tar xz --strip-components=1 -C "$SRC"
fi
for p in "$HERE"/patches/meson-vdec-*.patch; do
  patch -R -s -f --dry-run -d "$SRC" -p1 < "$p" >/dev/null 2>&1 || patch -d "$SRC" -p1 < "$p"
done
scp_box "$BTV9_HOST:/boot/config-$KVER" "$SRC/.config"
[ -d "$WORK/cache/$TC" ] || curl -fsSL "https://github.com/ophub/kernel/releases/download/toolchain/$TC.tar.xz" | tar xJ -C "$WORK/cache"
docker run --platform linux/arm64 --rm -v "$WORK:/work" -e KVER="$KVER" -e TC="$TC" -e SRC="/work/src/$(basename "$SRC")" docker.io/library/debian:trixie bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq && apt-get install -y -qq make gcc bc bison flex libssl-dev libelf-dev python3 dwarves kmod >/dev/null
  cd "$SRC"
  K="ARCH=arm64 CROSS_COMPILE=/work/cache/$TC/bin/aarch64-none-linux-gnu- LOCALVERSION=-ophub"
  make $K olddefconfig >/dev/null
  make $K -j"$(nproc)" modules_prepare >/dev/null
  make $K -j"$(nproc)" M=drivers/staging/media/meson/vdec KBUILD_MODPOST_WARN=1 modules 2>&1 | grep -v "undefined!" | tail -4
  /work/cache/$TC/bin/aarch64-none-linux-gnu-strip --strip-debug -o /work/build/meson-vdec.ko drivers/staging/media/meson/vdec/meson-vdec.ko
  /usr/sbin/modinfo -F vermagic /work/build/meson-vdec.ko | grep -q "^$KVER " || { echo "vermagic diferente de $KVER"; exit 1; }
'
echo "OK: $WORK/build/meson-vdec.ko"
if [ "${1:-}" = "--deploy" ]; then
  ssh_box "! pgrep -x mpv >/dev/null || { echo 'feche o vídeo antes de instalar'; exit 1; }; mkdir -p /lib/modules/$KVER/updates"
  scp_box "$WORK/build/meson-vdec.ko" "$BTV9_HOST:/lib/modules/$KVER/updates/meson-vdec.ko"
  ssh_box "depmod $KVER && rmmod meson_vdec && modprobe meson_vdec && modinfo -n meson_vdec"
fi
