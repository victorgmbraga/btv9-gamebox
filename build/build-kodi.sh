#!/bin/bash
# Compila o Kodi próprio do BTV9 e, com --deploy, instala em /opt/btv9/kodi: interface mais fluida (até ~55 quadros/s; o
# do Debian para em 30) e H.264/VP9 pelo decodificador do aparelho.
#   ./build-kodi.sh             só compila (resultado em work/build/kodi-btv9/)
#   ./build-kodi.sh --deploy    compila e instala no aparelho (BTV9_HOST)
#   ./build-kodi.sh --rollback  volta a versão anterior no aparelho (ou apaga se era a primeira: abre o do Debian)
# São dois arquivos, das mesmas versões do Debian 13:
#   kodi.bin          Kodi 21.2 só com GBM + GLES 2 e ALSA, com build/patches/kodi-21.2-btv9.patch
#   libavcodec.so.61  FFmpeg com os decodificadores v4l2m2m entregando o quadro sem cópia (mesmo patch do build-mpv.sh,
#                     mas com todos os formatos)
# Skin, dados e complementos binários vêm do Kodi do Debian, que continua instalado: o midia/Kodi.sh só usa este quando a
# versão do pacote é a mesma (arquivo "versao"). Se o Debian atualizar o Kodi, compile de novo.
# A primeira compilação baixa ~3 GB de dependências e leva cerca de meia hora com 4 núcleos; as outras usam o ccache.
. "$(dirname "$0")/common.sh"
DEST=/opt/btv9/kodi
OUT="$WORK/build/kodi-btv9"
SRC="$WORK/src/kodi-btv9"
VERSAO=2:21.2+dfsg-4

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "if pgrep -x kodi.bin >/dev/null; then echo 'feche o Kodi antes'; exit 1; fi
    if [ -d $DEST.prev ]; then rm -rf $DEST && mv $DEST.prev $DEST && echo 'Kodi anterior restaurado'; else rm -rf $DEST && echo 'Kodi próprio removido (voltou ao do Debian)'; fi"
  exit
fi

mkdir -p "$OUT" "$SRC"
cp "$HERE/patches/kodi-21.2-btv9.patch" "$SRC/kodi.patch"
cp "$HERE/patches/ffmpeg-7.1-v4l2-drmprime-btv9.patch" "$SRC/ffmpeg.patch"

if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
# imagem com as dependências ARM64 do pacote do Kodi, guardada entre as compilações
docker image inspect btv9-kodi >/dev/null 2>&1 || docker build --platform linux/amd64 -t btv9-kodi - <<'D'
FROM docker.io/library/debian:trixie
ENV DEBIAN_FRONTEND=noninteractive
RUN sed -i "s/^Types: deb$/Types: deb deb-src/" /etc/apt/sources.list.d/debian.sources && dpkg --add-architecture arm64 && \
    apt-get update -qq && apt-get install -y -qq --no-install-recommends ca-certificates dpkg-dev crossbuild-essential-arm64 \
    ccache cmake ninja-build patch
RUN apt-get build-dep -y --no-install-recommends -a arm64 -P cross,nocheck --arch-only kodi
D

docker run --platform linux/amd64 --rm -i -v "$WORK:/work" -e VERSAO="$VERSAO" btv9-kodi bash -s <<'C'
set -e
cd /work/src/kodi-btv9
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig
export CCACHE_DIR=$PWD/ccache CCACHE_NOHASHDIR=1
O=/work/build/kodi-btv9
T=aarch64-linux-gnu

# fontes do Debian, refeitas quando a versão ou o patch muda
apt-get update -qq
fonte() {  # fonte PACOTE VERSAO
  local id="$2 $(sha256sum < $1.patch)"
  [ "$(cat $1.id 2>/dev/null)" != "$id" ] || return 0
  rm -rf $1 $1-build $1.tmp
  mkdir $1.tmp
  (cd $1.tmp && apt-get source -q $1=$2 >/dev/null 2>&1 && mv $1-*/ ../$1)
  rm -rf $1.tmp
  patch -s -d $1 -p1 < $1.patch
  echo "$id" > $1.id
}
fonte ffmpeg "$(apt-cache showsrc ffmpeg | sed -n 's/^Version: //p' | sort -V | tail -1)"
fonte kodi "$VERSAO"

mkdir -p ffmpeg-build
cd ffmpeg-build
[ -f config.h ] || ../ffmpeg/configure --prefix=/usr --libdir=/usr/lib/$T --enable-cross-compile --cross-prefix=$T- \
  --arch=aarch64 --target-os=linux --cpu=cortex-a53 --pkg-config=pkg-config --enable-shared --disable-static \
  --disable-programs --disable-doc --disable-debug --enable-gpl --disable-autodetect --enable-zlib --enable-libdrm \
  --enable-v4l2-m2m --disable-avdevice --disable-avformat --disable-avfilter --disable-swscale --disable-postproc >/dev/null
make -s -j"$(nproc)" libavcodec/libavcodec.so.61 2>/dev/null
cd ..

S=$PWD/kodi
cd $S
if [ ! -f ferramentas/bin/TexturePacker ]; then
  for t in JsonSchemaBuilder TexturePacker; do
    env -u PKG_CONFIG_LIBDIR cmake -GNinja -Stools/depends/native/$t/src -Bferramentas/$t -DCMAKE_INSTALL_PREFIX=$S/ferramentas \
      -DKODI_SOURCE_DIR=$S -DCMAKE_CXX_FLAGS=-DTARGET_POSIX >/dev/null
    ninja -C ferramentas/$t install >/dev/null
  done
  make -f debian/rules embedded-libs >/dev/null
fi
cd ..
D=$S/tools/depends/target
resumo() { sha256sum "$1" | cut -d' ' -f1; }
F="-O3 -mcpu=cortex-a53 -fno-semantic-interposition -D_XBMC -DDEB_VERSION=\\\"btv9\\\""
[ -f kodi-build/build.ninja ] || cmake -GNinja -S$S -Bkodi-build -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_C_COMPILER=$T-gcc -DCMAKE_CXX_COMPILER=$T-g++ \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
  -DCMAKE_LIBRARY_ARCHITECTURE=$T -DPKG_CONFIG_EXECUTABLE=/usr/bin/$T-pkg-config \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib/$T \
  -DCMAKE_C_FLAGS="$F" -DCMAKE_CXX_FLAGS="$F" -DCMAKE_C_FLAGS_RELEASE=-DNDEBUG -DCMAKE_CXX_FLAGS_RELEASE=-DNDEBUG \
  -DCMAKE_EXE_LINKER_FLAGS="-latomic -lpthread -Wl,--as-needed" \
  -DWITH_ARCH=aarch64 -DNEON=False -DAPP_RENDER_SYSTEM=gles -DCORE_PLATFORM_NAME=gbm \
  -DWITH_JSONSCHEMABUILDER=$S/ferramentas/bin/JsonSchemaBuilder -DWITH_TEXTUREPACKER=$S/ferramentas/bin/TexturePacker \
  -DENABLE_{AIRTUNES,ALSA,AVAHI,BLURAY,CEC,DBUS,MICROHTTPD,NFS,OPTICAL,SMBCLIENT,UDEV,UPNP,XSLT,LIRCCLIENT}=ON \
  -DENABLE_{DVDCSS,EVENTCLIENTS,MYSQLCLIENT,PULSEAUDIO,PIPEWIRE,VAAPI,VDPAU,TESTING}=OFF \
  -DENABLE_INTERNAL_{CROSSGUID,DATE,FFMPEG,KISSFFT,RapidJSON,TZDATA}=OFF -DENABLE_INTERNAL_LIBDVD=ON \
  -DLIBDVDREAD_URL=$D/libdvdread/libdvdread-embedded.tar.xz -DLIBDVDREAD_HASH="SHA256=$(resumo $D/libdvdread/libdvdread-embedded.tar.xz)" \
  -DLIBDVDNAV_URL=$D/libdvdnav/libdvdnav-embedded.tar.xz -DLIBDVDNAV_HASH="SHA256=$(resumo $D/libdvdnav/libdvdnav-embedded.tar.xz)"
ninja -C kodi-build kodi-gbm | tail -1

$T-strip -o $O/libavcodec.so.61 ffmpeg-build/libavcodec/libavcodec.so.61
$T-strip -o $O/kodi.bin kodi-build/kodi-gbm
echo "$VERSAO" > $O/versao
C
echo "OK: $OUT"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  # com o Kodi aberto o Wi-Fi do aparelho fica lento demais para o envio
  ssh_box "! pgrep -x kodi.bin >/dev/null" || { echo "feche o Kodi no aparelho antes"; exit 1; }
  tar -C "$OUT" -cJf - kodi.bin libavcodec.so.61 versao | ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xJf - --no-same-owner -C $DEST.novo &&
    { ! LD_LIBRARY_PATH=$DEST.novo ldd $DEST.novo/kodi.bin | grep 'not found'; } &&
    rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado em $DEST"
fi
