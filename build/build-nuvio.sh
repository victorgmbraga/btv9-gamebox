#!/bin/bash
# Compila o Nuvio Legacy (filmes e séries com complementos do Stremio, C/SDL2, licença GPL-3) para o BTV9 e, com --deploy,
# instala em /opt/btv9/nuvio: interface e vídeo em 1080p, a interface a 60 quadros/s e o vídeo pelo decodificador do aparelho.
#   ./build-nuvio.sh             só compila (resultado em work/build/nuvio-btv9/)
#   ./build-nuvio.sh --deploy    compila e instala no aparelho (BTV9_HOST)
#   ./build-nuvio.sh --rollback  volta a versão anterior no aparelho (ou apaga se era a primeira)
# O lançador (midia/Nuvio.sh) vem do install.sh: rode ele no aparelho depois do primeiro --deploy. Precisa do Mesa e do SDL2
# do BTV9 (build-mesa.sh e build-sdl2.sh). Uso, complementos e limites: docs/11-nuvio.md.
# O que é compilado:
#   nuvio             o app, do commit abaixo, com patches/nuvio-2.0.8-btv9.patch. Sem as chaves dos serviços do projeto:
#                     não há conta nem sincronização, e nenhum registro é enviado
#   libmpv.so.2       mpv 0.40 do Debian com uma saída (vo=btv9) que entrega o quadro ao app, que o põe num plano da tela
#   libavcodec.so.61  FFmpeg do Debian com o v4l2m2m sem cópia (mesmo patch do build-mpv.sh), ajustes para o HEVC e os
#                     formatos de filme (AC3, DTS, TrueHD...)
# O resto (libavformat, libass...) vem dos pacotes do Debian. O mpv do sistema e o do YouTube não mudam.
. "$(dirname "$0")/common.sh"
COMMIT=cfff24c5f7a6eab4e437e783c0547eec0dd99eef
VERSAO=2.0.8
DEST=/opt/btv9/nuvio
OUT="$WORK/build/nuvio-btv9"
SRC="$WORK/src/nuvio-btv9"
P="$HERE/patches"

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "if pgrep -x nuvio >/dev/null; then echo 'feche o Nuvio antes'; exit 1; fi
    if [ -d $DEST.prev ]; then rm -rf $DEST && mv $DEST.prev $DEST && echo 'Nuvio anterior restaurado'
    else rm -rf $DEST /opt/btv9/midia/Nuvio.sh /opt/btv9/midia/media/Nuvio.png && echo 'Nuvio removido'; fi"
  exit
fi

mkdir -p "$OUT" "$SRC"
cp "$HERE/mesa-cross-arm64.txt" "$SRC/cross-arm64.txt"
cat "$P/ffmpeg-7.1-v4l2-drmprime-btv9.patch" "$P/ffmpeg-7.1-filmes-btv9.patch" > "$SRC/ffmpeg.patch"
cat "$P/mpv-0.40.0-dmabuf-btv9.patch" "$P/mpv-0.40.0-libmpv-btv9.patch" > "$SRC/mpv.patch"

# o app, refeito quando o commit ou o patch muda
A="$SRC/app"
ID="$COMMIT $(sha256sum < "$P/nuvio-2.0.8-btv9.patch")"
if [ "$(cat "$SRC/app.id" 2>/dev/null)" != "$ID" ]; then
  rm -f "$SRC/app.id"
  [ -d "$A/.git" ] || git init -q "$A"
  git -C "$A" cat-file -e "$COMMIT^{commit}" 2>/dev/null ||
    git -C "$A" fetch -q --depth 1 https://github.com/iqui27/nuvio-native-legacy.git "$COMMIT"
  git -C "$A" checkout -q -f --detach "$COMMIT"
  git -C "$A" clean -fdq
  git -C "$A" apply "$P/nuvio-2.0.8-btv9.patch"
  echo "$ID" > "$SRC/app.id"
fi

if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
# imagem com as dependências ARM64, guardada entre as compilações
docker image inspect btv9-nuvio >/dev/null 2>&1 || docker build --platform linux/amd64 -t btv9-nuvio - <<'D'
FROM docker.io/library/debian:trixie
ENV DEBIAN_FRONTEND=noninteractive
RUN sed -i "s/^Types: deb$/Types: deb deb-src/" /etc/apt/sources.list.d/debian.sources && dpkg --add-architecture arm64 && \
    apt-get update -qq && apt-get install -y -qq --no-install-recommends \
    ca-certificates dpkg-dev gcc libc6-dev make meson ninja-build patch pkg-config python3 crossbuild-essential-arm64 \
    libdrm-dev:arm64 zlib1g-dev:arm64 libass-dev:arm64 libplacebo-dev:arm64 libasound2-dev:arm64 \
    libavcodec-dev:arm64 libavformat-dev:arm64 libavfilter-dev:arm64 libswscale-dev:arm64 libswresample-dev:arm64 \
    libsdl2-dev:arm64 libsdl2-image-dev:arm64 libsdl2-ttf-dev:arm64 libgles-dev:arm64 libegl-dev:arm64
D

docker run --platform linux/amd64 --rm -i -v "$WORK:/work" -e VERSAO="$VERSAO" btv9-nuvio bash -s <<'C'
set -e
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig LC_ALL=C
T=aarch64-linux-gnu
L=/usr/lib/$T
O=/work/build/nuvio-btv9
rm -rf "$O"/*
mkdir -p $O/lib
cd /work/src/nuvio-btv9

# fontes do Debian, refeitas quando a versão ou o patch muda
apt-get update -qq
for p in ffmpeg mpv; do
  v=$(apt-cache showsrc $p | sed -n "s/^Version: //p" | sort -V | tail -1)
  id="$v $(sha256sum < $p.patch)"
  [ "$(cat $p.id 2>/dev/null)" != "$id" ] || continue
  rm -rf $p $p-build $p.tmp
  mkdir $p.tmp
  (cd $p.tmp && apt-get source -q $p >/dev/null 2>&1 && mv $p-*/ ../$p)
  rm -rf $p.tmp
  patch -s -d $p -p1 < $p.patch
  echo "$id" > $p.id
done

mkdir -p ffmpeg-build
cd ffmpeg-build
[ -f config.h ] || ../ffmpeg/configure --prefix=/usr --libdir=$L --enable-cross-compile \
  --cross-prefix=$T- --arch=aarch64 --target-os=linux --cpu=cortex-a53 --pkg-config=pkg-config \
  --enable-shared --disable-static --disable-programs --disable-doc --disable-debug --enable-gpl \
  --disable-autodetect --enable-zlib --enable-libdrm --enable-v4l2-m2m \
  --disable-avdevice --disable-avformat --disable-avfilter --disable-swscale --disable-postproc \
  --disable-decoders --enable-decoder=h264,h264_v4l2m2m,hevc,hevc_v4l2m2m,vp9,vp9_v4l2m2m,vp8,vp8_v4l2m2m,mpeg2video,mpeg2_v4l2m2m,mpeg1video,mpeg4,mpeg4_v4l2m2m,msmpeg4v3,vc1,wmv3,aac,aac_latm,ac3,eac3,dca,truehd,mlp,opus,mp2,mp3,mp3float,vorbis,flac,alac,wmav2,wmapro,pcm_s16le,pcm_s24le,pcm_s16be,pcm_bluray,pcm_dvd,png,mjpeg,webp,fits,exr,ass,ssa,srt,subrip,webvtt,movtext,text,pgssub,dvdsub,dvbsub,ccaption \
  --disable-encoders --enable-encoder=png,mjpeg,cinepak,pcm_s16le >/dev/null
make -s -j"$(nproc)" libavcodec/libavcodec.so.61 2>/dev/null
cd ..

[ -f mpv-build/build.ninja ] || meson setup mpv-build mpv --cross-file cross-arm64.txt --prefix=/usr --buildtype=release \
  -Dc_args=-mcpu=cortex-a53 --auto-features=disabled -Dgpl=true -Dlibmpv=true -Dcplayer=false -Dbuild-date=false \
  -Dzlib=enabled -Diconv=enabled -Dalsa=enabled -Dgl=disabled >/dev/null
ninja -C mpv-build | tail -1

# o app: um arquivo C por objeto, sem as chaves dos serviços (vazias = recurso desligado)
mkdir -p app-build
cat > app-build/Makefile <<'M'
CC = aarch64-linux-gnu-gcc
D = libdrm sdl2 SDL2_image SDL2_ttf glesv2 egl zlib
CF := $(shell pkg-config --cflags $(D))
LF := $(shell pkg-config --libs $(D))
SEM = SUPABASE_URL SUPABASE_ANON_KEY TV_LOGIN_BASE TRAKT_CLIENT_ID TRAKT_CLIENT_SECRET SIMKL_CLIENT_ID SIMKL_APP \
      TMDB_API_KEY SEEKR_API_KEY REC_URL DISCORD_CLIENT_ID
DEF = -DNV_LINUX_DESKTOP -DNV_BTV9 -DNV_VERSAO='"$(VERSAO)"' $(foreach k,$(SEM),-DNV_$(k)='""')
F = ../app/src
S = $(wildcard $(F)/*.c $(F)/dts/*.c)
O = $(S:$(F)/%.c=o/%.o)

nuvio: $(O)
	@$(CC) -o $@ $^ $(LF) -ldl -pthread -lm -s -Wl,--export-dynamic-symbol=drmModePageFlip

o/%.o: $(F)/%.c
	@mkdir -p $(@D)
	@$(CC) -w -O2 -mcpu=cortex-a53 $(DEF) -I$(F) -I../mpv/include/mpv $(CF) -c $< -o $@
M
# sem dependência dos .h: refaz tudo quando o app ou a compilação muda
id=$(cat app.id app-build/Makefile mpv/include/mpv/*.h | sha256sum)
if [ "$(cat app-build/id 2>/dev/null)" != "$id" ]; then rm -rf app-build/o app-build/nuvio; echo "$id" > app-build/id; fi
make -s -C app-build -j"$(nproc)"

cp app-build/nuvio app/LICENSE $O/
cp -r app/deploy/app/art app/deploy/app/fonts app/deploy/app/licencas $O/
# só o catálogo; as fontes de vídeo são de quem usa (docs/11-nuvio.md)
printf 'Cinemeta\thttps://v3-cinemeta.strem.io/manifest.json\t0\t1\t0\n' > $O/art/addons.txt
$T-strip -o $O/lib/libavcodec.so.61 ffmpeg-build/libavcodec/libavcodec.so.61
$T-strip -o $O/lib/libmpv.so.2 mpv-build/libmpv.so.2
cp -L $L/libSDL2_ttf-2.0.so.0 $O/lib/
# todo símbolo que as outras bibliotecas do FFmpeg e a libmpv pedem precisa existir na libavcodec enxuta
for f in $L/libavformat.so.61 $L/libavfilter.so.10 $O/lib/libmpv.so.2; do $T-nm -D -u $f; done |
  sed -n "s/.* \([a-z0-9_]*\)@LIBAVCODEC_61$/\1/p" | sort -u > pede.txt
$T-nm -D --defined-only $O/lib/libavcodec.so.61 | sed "s/.* //; s/@.*//" | sort -u > tem.txt
[ -s pede.txt ]
falta=$(comm -23 pede.txt tem.txt); [ -z "$falta" ] || { echo "faltam na libavcodec: $falta"; exit 1; }
C
echo "OK: $OUT"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  ssh_box "! pgrep -x nuvio >/dev/null" || { echo "feche o Nuvio no aparelho antes"; exit 1; }
  tar -C "$OUT" -czf - . | ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xzf - --no-same-owner -C $DEST.novo &&
    { ! LD_LIBRARY_PATH=$DEST.novo/lib ldd $DEST.novo/nuvio $DEST.novo/lib/libmpv.so.2 | grep 'not found'; } &&
    rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && chmod 755 $DEST && mkdir -p /opt/btv9/midia/media &&
    cp $DEST/art/marcas/logo-novo-horizontal.png /opt/btv9/midia/media/Nuvio.png && echo instalado em $DEST &&
    { [ -x /opt/btv9/midia/Nuvio.sh ] || echo 'para aparecer no menu, rode o install.sh no aparelho'; }"
fi
