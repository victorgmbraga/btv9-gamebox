#!/bin/sh
# BTV9: Nintendo 64 no mupen64plus (build/build-mupen64plus.sh). Uso: n64.sh ROM
# Recompilador dinâmico (ARM64), vídeo Rice (GLES2), RSP em HLE. Tela cheia no modo atual da TV: uma
# resolução diferente faz o SDL (kmsdrm) trocar o modo da TV. Configuração em ~/.config/mupen64plus.
M=/opt/btv9/mupen64plus
# alfa 255 na tela (evita a imagem fantasma do OSD do Amlogic)
export LD_PRELOAD=/opt/btv9/btv9-opaque.so
mkdir -p "$HOME/.config/mupen64plus"
ROM="$1"
# o core não lê .zip: extrai a ROM para a RAM (/tmp) e apaga ao sair
case "$ROM" in
  *.zip|*.ZIP)
    TMP=$(mktemp -d /tmp/n64.XXXXXX)
    trap 'rm -rf "$TMP"' EXIT
    python3 -I - "$ROM" "$TMP" <<'PY' || exit 1
import sys, zipfile, os
with zipfile.ZipFile(sys.argv[1]) as z:
    roms = [i for i in z.infolist() if os.path.splitext(i.filename)[1].lower() in (".z64", ".n64", ".v64")]
    if not roms:
        sys.exit("nenhuma ROM .z64/.n64/.v64 no zip")
    i = roms[0]
    with z.open(i) as f, open(os.path.join(sys.argv[2], "rom" + os.path.splitext(i.filename)[1].lower()), "wb") as o:
        o.write(f.read())
PY
    ROM=$(ls "$TMP"/rom.*) ;;
esac
"$M/bin/mupen64plus" --nosaveoptions \
  --corelib "$M/lib/libmupen64plus.so.2" --plugindir "$M/lib/mupen64plus" --datadir "$M/share/mupen64plus" \
  --configdir "$HOME/.config/mupen64plus" \
  --emumode 2 --fullscreen --resolution 1280x720 \
  --gfx mupen64plus-video-rice --audio mupen64plus-audio-sdl --input mupen64plus-input-sdl \
  --rsp mupen64plus-rsp-hle "$ROM"
