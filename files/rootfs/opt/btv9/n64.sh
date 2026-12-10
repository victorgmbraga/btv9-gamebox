#!/bin/sh
# BTV9: Nintendo 64 no mupen64plus (build/build-mupen64plus.sh). Uso: n64.sh ROM
# Recompilador dinâmico (ARM64), vídeo Rice (GLES2), RSP em HLE. Tela cheia no modo atual da TV: uma
# resolução diferente faz o SDL (kmsdrm) trocar o modo da TV. Configuração em ~/.config/mupen64plus.
M=/opt/btv9/mupen64plus
. /opt/btv9/gpu-env.sh
# alfa opaco no scanout (XR24, custo zero por quadro; evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
mkdir -p "$HOME/.config/mupen64plus"
ROM="$1"
# o core não lê .zip: extrai a ROM para /tmp (sem Python nem buffer duplo na RAM) e apaga ao sair
case "$ROM" in
  *.zip|*.ZIP)
    TMP=$(mktemp -d /tmp/n64.XXXXXX)
    trap 'rm -rf "$TMP"' EXIT
    unzip -q -o -j "$ROM" -d "$TMP" || exit 1
    ROM=$(find "$TMP" -maxdepth 1 -type f \( -iname '*.z64' -o -iname '*.n64' -o -iname '*.v64' \) | head -1)
    [ -n "$ROM" ] || { echo "nenhuma ROM .z64/.n64/.v64 no zip" >&2; exit 1; } ;;
esac
# com o SDL2 do BTV9 (/opt/btv9/sdl2), renderiza em 480p (640x480 em 4:3, 2x N64) e amplia para 720p no hardware KMS
RES=1280x720
if [ -f /opt/btv9/sdl2/libSDL2-2.0.so.0 ] && [ "${BTV9_KMS_HEIGHT:-480}" != 0 ]; then
  export BTV9_KMS_HEIGHT="${BTV9_KMS_HEIGHT:-480}"
  W=$(( (1280 * BTV9_KMS_HEIGHT + 719) / 720 ))
  RES="${W}x${BTV9_KMS_HEIGHT}"
fi
"$M/bin/mupen64plus" --nosaveoptions \
  --corelib "$M/lib/libmupen64plus.so.2" --plugindir "$M/lib/mupen64plus" --datadir "$M/share/mupen64plus" \
  --configdir "$HOME/.config/mupen64plus" \
  --emumode 2 --fullscreen --resolution "$RES" \
  --gfx mupen64plus-video-rice --audio mupen64plus-audio-sdl --input mupen64plus-input-sdl \
  --rsp mupen64plus-rsp-hle "$ROM"
