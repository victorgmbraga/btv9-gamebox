#!/bin/bash
# Compila o Lighthouse (Banjo-Kazooie, HarbourMasters) para a Mali-450 e, com --deploy, instala no aparelho.
#   ./build-lighthouse.sh            só compila
#   ./build-lighthouse.sh --deploy   compila e instala em /opt/btv9/lighthouse
# patches/jogos/lighthouse/lighthouse-gl21.patch adapta os shaders para GLSL 1.20 (a Mali-450 só tem OpenGL 2.1).
# Os dados do jogo (bk.o2r) são gerados no aparelho a partir do SEU ROM: ver docs/05-jogos-nativos.md.
. "$(dirname "$0")/common.sh"
SRC="$WORK/src/lighthouse"
if [ ! -d "$SRC" ]; then
  git clone https://github.com/HarbourMasters/Lighthouse.git "$SRC"
  git -C "$SRC" checkout -q 9ad3b27 && git -C "$SRC" submodule update --init --recursive
  git -C "$SRC/libultraship" apply "$HERE/patches/jogos/lighthouse/lighthouse-gl21.patch"
fi
need_docker
docker image inspect btv9-lighthouse >/dev/null 2>&1 || docker build --platform linux/arm64 -t btv9-lighthouse -f "$HERE/docker/lighthouse.Dockerfile" "$HERE/docker"
# -mcpu=cortex-a53: o padrão do projeto é -mcpu=native (CPU do PC), que gera instruções ilegais no B9
run_build btv9-lighthouse bash -c '
  set -e; cd /work/src/lighthouse
  cmake -H. -Bbuild-cmake -GNinja -DCMAKE_BUILD_TYPE=Release -DCPU_OPTION=-mcpu=cortex-a53
  cmake --build build-cmake --target GeneratePortO2R
  cmake --build build-cmake
'
echo "OK: $SRC/build-cmake/Lighthouse"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  # COPYFILE_DISABLE e o find: sem os arquivos ._* do macOS (o extrator do jogo tenta ler e falha)
  ( cd "$SRC/build-cmake" && COPYFILE_DISABLE=1 tar --no-xattrs -czf - Lighthouse lighthouse.o2r config.yml gamecontrollerdb.txt -C .. assets ) | \
    ssh "${SSHOPTS[@]}" "$BTV9_HOST" 'rm -rf /tmp/lh && mkdir /tmp/lh && tar xzf - -C /tmp/lh && find /tmp/lh -name "._*" -delete &&
      mkdir -p /opt/btv9/lighthouse && cp -r /tmp/lh/. /opt/btv9/lighthouse/ && rm -rf /tmp/lh && chown -R root:root /opt/btv9/lighthouse && echo instalado'
fi
