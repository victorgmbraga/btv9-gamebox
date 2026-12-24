#!/bin/bash
# Compila o player do app de YouTube (Loveseat) para o BTV9 e, com --deploy, instala em /opt/btv9/mpv: 1080p a 60
# quadros/s sem perdas, o que o mpv e o FFmpeg do Debian não conseguem neste aparelho.
#   ./build-mpv.sh             só compila (resultado em work/build/mpv-btv9/)
#   ./build-mpv.sh --deploy    compila e instala no aparelho (BTV9_HOST)
#   ./build-mpv.sh --rollback  volta a versão anterior no aparelho (ou apaga se era a primeira)
# São dois arquivos, das mesmas versões do Debian 13:
#   libavcodec.so.61  FFmpeg com os decodificadores v4l2m2m entregando o quadro sem cópia (DRM PRIME, patch usado pelo
#                     LibreELEC) e sessão nova do decodificador a cada salto. Só com os formatos que o YouTube usa.
#   mpv               mpv só com Wayland, ALSA e Lua; a saída dmabuf-wayland ganhou correções e a interface desenhada
#                     numa thread própria, recortada à área em uso.
# O resto (libavformat, libass...) vem dos pacotes do Debian. O mpv do sistema não muda.
. "$(dirname "$0")/common.sh"
DEST=/opt/btv9/mpv
OUT="$WORK/build/mpv-btv9"
SRC="$WORK/src/mpv-btv9"

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "if [ -d $DEST.prev ]; then rm -rf $DEST && mv $DEST.prev $DEST && echo 'mpv anterior restaurado'; else rm -rf $DEST && echo 'mpv local removido (voltou ao do Debian)'; fi"
  exit
fi

mkdir -p "$OUT" "$SRC"
cp "$HERE/mesa-cross-arm64.txt" "$SRC/cross-arm64.txt"
cp "$HERE/patches/ffmpeg-7.1-v4l2-drmprime-btv9.patch" "$SRC/ffmpeg.patch"
cp "$HERE/patches/mpv-0.40.0-dmabuf-btv9.patch" "$SRC/mpv.patch"

if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
docker run --platform linux/amd64 --rm -v "$WORK:/work" -e DEST="$DEST" docker.io/library/debian:trixie bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive
  sed -i "s/^Types: deb$/Types: deb deb-src/" /etc/apt/sources.list.d/debian.sources
  dpkg --add-architecture arm64
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends \
    ca-certificates dpkg-dev gcc libc6-dev make meson ninja-build patch pkg-config python3 \
    libwayland-bin wayland-protocols crossbuild-essential-arm64 \
    libdrm-dev:arm64 zlib1g-dev:arm64 libass-dev:arm64 libplacebo-dev:arm64 liblua5.2-dev:arm64 libasound2-dev:arm64 \
    libavcodec-dev:arm64 libavformat-dev:arm64 libavfilter-dev:arm64 libswscale-dev:arm64 libswresample-dev:arm64 \
    libwayland-dev:arm64 libxkbcommon-dev:arm64 libegl-dev:arm64 libgl-dev:arm64 libgbm-dev:arm64 \
    libdisplay-info-dev:arm64 >/dev/null
  export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig
  cd /work/src/mpv-btv9
  # fontes do Debian, refeitas quando a versão ou o patch muda
  for p in ffmpeg mpv; do
    v=$(apt-cache showsrc $p | sed -n "s/^Version: //p" | sort -V | tail -1)
    id="$v $(sha256sum < $p.patch)"
    if [ "$(cat $p.id 2>/dev/null)" != "$id" ]; then
      rm -rf $p $p-build
      mkdir $p.tmp && (cd $p.tmp && apt-get source -q $p >/dev/null 2>&1 && mv $p-*/ ../$p) && rm -rf $p.tmp
      patch -d $p -p1 < $p.patch
      echo "$id" > $p.id
    fi
  done

  mkdir -p ffmpeg-build && cd ffmpeg-build
  # componentes: o que o YouTube usa e o que a libavformat e a libavfilter do Debian esperam achar (avpriv_*)
  [ -f config.h ] || ../ffmpeg/configure --prefix=/usr --libdir=/usr/lib/aarch64-linux-gnu --enable-cross-compile \
    --cross-prefix=aarch64-linux-gnu- --arch=aarch64 --target-os=linux --cpu=cortex-a53 --pkg-config=pkg-config \
    --enable-shared --disable-static --disable-programs --disable-doc --disable-debug --enable-gpl \
    --disable-autodetect --enable-zlib --enable-libdrm --enable-v4l2-m2m \
    --disable-avdevice --disable-avformat --disable-avfilter --disable-swscale --disable-postproc \
    --disable-decoders --enable-decoder=h264,h264_v4l2m2m,hevc_v4l2m2m,vp9,vp9_v4l2m2m,vp8,aac,opus,mp3float,vorbis,flac,pcm_s16le,png,mjpeg,webp,fits,exr,ass,ssa,srt,subrip,webvtt,movtext,text \
    --disable-bsfs --enable-bsf=h264_mp4toannexb,hevc_mp4toannexb,vp9_superframe,vp9_superframe_split,vp9_raw_reorder,aac_adtstoasc,extract_extradata,null,setts \
    --disable-encoders --enable-encoder=png,mjpeg,cinepak,pcm_s16le >/dev/null
  make -s -j"$(nproc)" libavcodec/libavcodec.so.61 2>/dev/null
  cd ..

  [ -f mpv-build/build.ninja ] || meson setup mpv-build mpv --cross-file cross-arm64.txt --prefix=/usr \
    --buildtype=release -Dc_args=-mcpu=cortex-a53 -Dc_link_args="-Wl,--disable-new-dtags,-rpath,$DEST" \
    --auto-features=disabled -Dgpl=true -Dlibmpv=false -Dbuild-date=false -Dlua=lua5.2 -Dzlib=enabled \
    -Diconv=enabled -Dalsa=enabled -Dwayland=enabled -Degl=enabled -Degl-wayland=enabled -Ddmabuf-wayland=enabled \
    -Dgl=enabled -Dplain-gl=enabled -Ddrm=enabled -Dgbm=enabled >/dev/null
  ninja -C mpv-build mpv | tail -1

  O=/work/build/mpv-btv9
  aarch64-linux-gnu-strip -o $O/libavcodec.so.61 ffmpeg-build/libavcodec/libavcodec.so.61
  aarch64-linux-gnu-strip -o $O/mpv mpv-build/mpv
  # todo símbolo que as outras bibliotecas do FFmpeg e o mpv pedem precisa existir na libavcodec enxuta
  export LC_ALL=C
  L=/usr/lib/aarch64-linux-gnu
  for f in $L/libavformat.so.61 $L/libavfilter.so.10 $O/mpv; do aarch64-linux-gnu-nm -D -u $f; done |
    sed -n "s/.* \([a-z0-9_]*\)@LIBAVCODEC_61$/\1/p" | sort -u > pede.txt
  aarch64-linux-gnu-nm -D --defined-only $O/libavcodec.so.61 | sed "s/.* //; s/@.*//" | sort -u > tem.txt
  [ -s pede.txt ]
  falta=$(comm -23 pede.txt tem.txt); [ -z "$falta" ] || { echo "faltam na libavcodec: $falta"; exit 1; }
'
echo "OK: $OUT"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  tar -C "$OUT" -cJf - mpv libavcodec.so.61 | ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xJf - --no-same-owner -C $DEST.novo &&
    { ! LD_LIBRARY_PATH=$DEST.novo ldd $DEST.novo/mpv | grep 'not found'; } &&
    LD_LIBRARY_PATH=$DEST.novo $DEST.novo/mpv --hwdec=help | grep -q 'h264_v4l2m2m-v4l2m2m)' &&
    rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado em $DEST"
fi
