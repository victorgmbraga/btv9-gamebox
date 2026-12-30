#!/bin/bash
# Compila o Perfect Dark (port do projeto de engenharia reversa, MIT) e, com --deploy, instala em /opt/btv9/perfectdark.
#   ./build-perfectdark.sh            só compila (resultado em work/build/perfectdark/)
#   ./build-perfectdark.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# O jogo lê a SUA ROM do cartão: ver docs/05-jogos-nativos.md. Compilação cruzada x86_64 -> ARM64 (~30 s).
# patches/jogos/perfectdark/perfectdark-gl21.patch: o port pede GLSL 1.30, e a Mali-450 só tem 1.20. O tamanho das texturas vai
# para o shader por uniforme (não há textureSize), e mipmaps e anisotropia só são pedidos quando ligados.
. "$(dirname "$0")/common.sh"
COMMIT=a4b58e6dd14d5842d588e9841efa8bceb8b86fc3
AJUSTES="$HERE/patches/jogos/perfectdark"
SRC="$WORK/src/perfect_dark"
OUT="$WORK/build/perfectdark"
DEST=/opt/btv9/perfectdark
baixar "$SRC" https://github.com/perfect-dark-pc-port/perfect_dark.git "$COMMIT"
git -C "$SRC" checkout -q -f . && git -C "$SRC" apply "$AJUSTES/perfectdark-gl21.patch"
mkdir -p "$OUT"
cruzado -w /work/src/perfect_dark btv9-cruzado bash -c '
  set -e
  git config --global --add safe.directory "*"
  cat > /tmp/arm64.cmake <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
EOF
  cmake -G"Unix Makefiles" -B/work/build/perfectdark/cmake -DCMAKE_TOOLCHAIN_FILE=/tmp/arm64.cmake -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="-mcpu=cortex-a53 -w" -DCMAKE_CXX_FLAGS="-mcpu=cortex-a53 -w" . >/dev/null
  cmake --build /work/build/perfectdark/cmake -j"$(nproc)" | tail -1
  aarch64-linux-gnu-strip -o /work/build/perfectdark/pd.arm64 /work/build/perfectdark/cmake/pd.arm64'
echo "OK: $OUT/pd.arm64"

if [ "${1:-}" = "--deploy" ]; then
  instalar "$OUT/pd.arm64" "$DEST"
  scp_box "$AJUSTES/pd.ini" "$BTV9_HOST:$DEST/pd.ini"      # opções de quem abre pela primeira vez
fi
