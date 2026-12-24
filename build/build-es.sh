#!/bin/bash
# Compila o EmulationStation do BTV9 (fork github.com/victorgmbraga/emulation-station-btv9, branch main).
# Normalmente não é preciso: o instalador baixa o binário pronto das Releases do fork.
#   ./build-es.sh            só compila (resultado em work/build/es/)
#   ./build-es.sh --deploy   compila, envia ao aparelho (BTV9_HOST) e reinicia o EmulationStation
#   ./build-es.sh --rollback volta o binário anterior no aparelho
. "$(dirname "$0")/common.sh"
DEST=/opt/emulationstation
SRC="$WORK/src/EmulationStation"

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "cd $DEST && [ -f emulationstation.prev ] && mv emulationstation.prev emulationstation.tmp && mv emulationstation emulationstation.prev && mv emulationstation.tmp emulationstation && systemctl restart emulationstation && sleep 3 && systemctl is-active emulationstation"
  exit
fi

[ -d "$SRC" ] || git clone --recurse-submodules -b main https://github.com/victorgmbraga/emulation-station-btv9.git "$SRC"
# aplica o patch de repouso real (0/12 fps) e sem depth buffer se o fork ainda não o tiver
if git -C "$SRC" apply --check "$HERE/patches/emulationstation-btv9-idle.patch" 2>/dev/null; then
  git -C "$SRC" apply "$HERE/patches/emulationstation-btv9-idle.patch"
fi
need_docker
mkdir -p "$WORK/build/es"
run_build btv9-build bash -c '
  set -e
  cd /work/build/es
  [ -f CMakeCache.txt ] || cmake /work/src/EmulationStation -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="-mcpu=cortex-a53" -DCMAKE_CXX_FLAGS="-mcpu=cortex-a53" \
    -DUSE_MESA_GLES=On -DGLSystem="Embedded OpenGL"
  make -j"$(nproc)"
  # o CMake do ES grava o executável na pasta dos fontes
  mv /work/src/EmulationStation/emulationstation emulationstation
  strip -o emulationstation.stripped emulationstation
'
echo "OK: $WORK/build/es/emulationstation.stripped"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  ( cd "$SRC" && COPYFILE_DISABLE=1 tar --no-xattrs -czf - resources ) | \
    ssh "${SSHOPTS[@]}" "$BTV9_HOST" "mkdir -p /tmp/es-res && tar xzf - -C /tmp/es-res && find /tmp/es-res -name '._*' -delete && cp -ru /tmp/es-res/resources/. $DEST/resources/ && rm -rf /tmp/es-res"
  scp_box "$WORK/build/es/emulationstation.stripped" "$BTV9_HOST:$DEST/emulationstation.new"
  ssh_box "cd $DEST && ldd emulationstation.new | grep 'not found' && { echo 'faltam bibliotecas, abortado'; rm emulationstation.new; exit 1; }
    cp -a emulationstation emulationstation.prev && mv emulationstation.new emulationstation && systemctl restart emulationstation && sleep 3 && systemctl is-active emulationstation"
  echo "Enviado. Para desfazer: $0 --rollback"
fi
