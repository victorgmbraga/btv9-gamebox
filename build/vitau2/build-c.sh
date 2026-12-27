#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Dentro do contêiner do build-vitau2.sh: a camada em C (libbtv9.so). /c = esta pasta, /w = fontes, /o = resultado
set -eu
O=/w/cache/obj; mkdir -p $O; rm -f $O/*.o
CC=aarch64-linux-gnu-gcc
F="-O2 -fPIC -mcpu=cortex-a53 -std=gnu11 -Wall -Wno-unused-function -Wno-unused-variable -Wno-incompatible-pointer-types -I/c -I$O -I/w/vita-headers/include -I/w/vita-headers/include/psp2 -I/w/libvita2d/libvita2d/include -I/usr/include/freetype2"
python3 /c/gen_shaders.py $O/shaders_gen.h /w/VitaU2/shaders/*.cg /w/libvita2d/libvita2d/shader/*.cg
set -- /c/gxm_gl.c /c/vbo.c /c/vita_sys.c /c/vita_font.c
for s in texture_bridge bloom mirror drops movie envmap; do set -- "$@" /w/VitaU2/src/vita_$s.c; done
for s in vita2d vita2d_draw vita2d_texture utils; do set -- "$@" /w/libvita2d/libvita2d/source/$s.c; done
for s; do $CC $F -c "$s" -o "$O/$(basename "$s" .c).o" & done
wait
[ "$(ls $O/*.o | wc -l)" = $# ]
$CC -shared -o /o/libbtv9.so $O/*.o -Wl,--wrap=sceGxmInitialize,--wrap=sceGxmBeginScene,--wrap=sceGxmEndScene,--wrap=pthread_attr_setstacksize -Wl,--no-undefined -lSDL2 -lGLESv2 -lfreetype -lpthread -lm
