#!/bin/sh
# BTV9: abre um jogo no RetroArch. Uso: ra.sh <nucleo> <rom>
# Procura o núcleo nos compilados localmente (/usr/local) e depois nos do apt.
. /opt/btv9/gpu-env.sh
core="$1"
# MAME 2003: alguns romsets só funcionam no MAME 2003-Plus (lista em mame2003plus.txt)
if [ "$core" = mame2003 ] && grep -qxF "$(basename "$2" .zip)" /opt/btv9/mame2003plus.txt 2>/dev/null; then
  core=mame2003_plus
fi
for d in /usr/local/lib/libretro /usr/lib/aarch64-linux-gnu/libretro; do
  if [ -f "$d/${core}_libretro.so" ]; then
    exec retroarch -L "$d/${core}_libretro.so" "$2"
  fi
done
echo "Núcleo ${core} não encontrado" >&2
exit 1
