# BTV9: ativa o Mesa Lima otimizado (/opt/btv9/mesa) e o SDL2 com escalonador KMS (/opt/btv9/sdl2)
# quando instalados (build/build-mesa.sh e build/build-sdl2.sh). Se não existirem, usa os do Debian.
if [ -f /opt/btv9/mesa/libEGL_mesa.so.0 ]; then
  export LD_LIBRARY_PATH="/opt/btv9/mesa${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export GBM_BACKENDS_PATH=/opt/btv9/mesa/gbm
fi
if [ -f /opt/btv9/sdl2/libSDL2-2.0.so.0 ]; then
  export LD_LIBRARY_PATH="/opt/btv9/sdl2${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
