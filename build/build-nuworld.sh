#!/bin/bash
# PROTÓTIPO: compila o NuWorld (Crash Bandicoot: The Wrath of Cortex) com o renderizador OpenGL 2.1 da Mali-450.
#   ./build-nuworld.sh             só compila
#   ./build-nuworld.sh --deploy    compila e copia para /opt/btv9/nuworld/NuWorld (BTV9_HOST); guarda o anterior em NuWorld.prev
# Fonte: work/src/nuworld, do fork, no commit abaixo (versão 0.12.0 com o renderizador). Os dados do jogo saem da ISO do dono, com
#   NuWorld --import, e nunca vão para o repositório.
. "$(dirname "$0")/common.sh"
COMMIT=25121ef1a8aa14778702ff1c0249d73a4f82b2df
SRC="$WORK/src/nuworld"
[ -d "$SRC" ] || git clone https://github.com/victorgmbraga/crashwoc-nuworld-wasm.git "$SRC"
if [ "$(git -C "$SRC" rev-parse HEAD)" != "$COMMIT" ]; then
  git -C "$SRC" cat-file -e "$COMMIT^{commit}" 2>/dev/null ||
    git -C "$SRC" fetch -q https://github.com/victorgmbraga/crashwoc-nuworld-wasm.git "$COMMIT"
  git -C "$SRC" checkout -q --detach "$COMMIT"
fi
git -C "$SRC" submodule update -q --init --recursive
need_docker
docker image inspect btv9-nuworld >/dev/null 2>&1 ||
  docker build --platform linux/arm64 -t btv9-nuworld -f "$HERE/docker/nuworld.Dockerfile" "$HERE/docker"
run_build btv9-nuworld bash -c '
  set -e
  git config --global --add safe.directory "*"
  B=/work/build/nuworld-arm64
  [ -f $B/build.ninja ] || cmake -S /work/src/nuworld -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=/usr/lib/llvm-22/bin/clang -DCMAKE_CXX_COMPILER=/usr/lib/llvm-22/bin/clang++ \
    -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DCMAKE_C_FLAGS=-mcpu=cortex-a53 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a53 -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld \
    -DNUWORLD_GL21=ON -DNUWORLD_TESTS=OFF -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF \
    -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_CAMERA=OFF -DSDL_GPU=OFF -DSDL_VULKAN=OFF
  cmake --build $B -j"$(nproc)" --target crashwoc-nuworld
  strip -o $B/NuWorld.stripped $B/NuWorld
'
BIN="$WORK/build/nuworld-arm64/NuWorld.stripped"
echo "OK: $BIN"
if [ "${1:-}" = "--deploy" ]; then
  need_box
  D=/opt/btv9/nuworld
  ssh_box "mkdir -p $D"
  scp_box "$BIN" "$BTV9_HOST:$D/NuWorld.novo"
  scp_box "$HERE/../files/rootfs$D/settings.toml" "$BTV9_HOST:$D/settings.toml"
  ssh_box "cd $D && chmod 755 NuWorld.novo && { [ ! -f NuWorld ] || cp -a NuWorld NuWorld.prev; } && mv NuWorld.novo NuWorld && echo instalado"
fi
