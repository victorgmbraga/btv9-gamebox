#!/bin/bash
# Compila o launcher do BTV9 (launcher/): a tela inicial própria, com os atalhos escritos à mão em
# ~/.config/btv9-launcher/atalhos.conf, no lugar do EmulationStation. Uso: docs/12-launcher.md.
#   ./build-launcher.sh            só compila (resultado em work/build/launcher/)
#   ./build-launcher.sh --deploy   compila, envia ao aparelho (BTV9_HOST) e reinicia o launcher, se ele for o menu em uso
#   ./build-launcher.sh --rollback volta o binário anterior no aparelho
. "$(dirname "$0")/common.sh"
DEST=/opt/btv9/launcher
OUT="$WORK/build/launcher"
REINICIA="if systemctl is-active -q btv9-launcher; then systemctl restart btv9-launcher; sleep 3; systemctl is-active btv9-launcher; fi"

if [ "${1:-}" = "--rollback" ]; then
  ssh_box "cd $DEST && [ -f btv9-launcher.prev ] || { echo 'sem versão anterior'; exit 1; }
    for f in btv9-launcher VERSION; do mv \$f \$f.tmp; mv \$f.prev \$f; mv \$f.tmp \$f.prev; done; head -1 VERSION; $REINICIA"
  exit
fi

need_docker
mkdir -p "$OUT"
run_build -v "$HERE/../launcher:/launcher:ro" -w /launcher btv9-build \
  make -j"$(nproc)" SAIDA=/work/build/launcher CXXFLAGS="-O2 -g1 -mcpu=cortex-a53"
run_build -w /work/build/launcher btv9-build strip -o btv9-launcher.stripped btv9-launcher
echo "OK: $OUT/btv9-launcher.stripped"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  ssh_box "mkdir -p $DEST"
  scp_box "$OUT/btv9-launcher.stripped" "$BTV9_HOST:$DEST/btv9-launcher.new"
  ssh_box "cd $DEST && ldd btv9-launcher.new | grep 'not found' && { echo 'faltam bibliotecas, abortado'; rm btv9-launcher.new; exit 1; }
    [ ! -f btv9-launcher ] || for f in btv9-launcher VERSION; do cp -a \$f \$f.prev; done
    chmod 755 btv9-launcher.new && mv btv9-launcher.new btv9-launcher && echo 'local $(date +%Y.%m.%d)' > VERSION && $REINICIA"
  echo "Enviado. Para desfazer: $0 --rollback"
fi
