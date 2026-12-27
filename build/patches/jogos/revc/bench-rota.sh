#!/bin/bash
# Roda no BTV9 como root: percorre a rota do btv9bench.cpp e mostra abertura, quadros por segundo, travadas e RAM.
#   ./bench-rota.sh                 uma rodada com o limite padrão (40 MB)
#   ./bench-rota.sh 40 95 95 40     uma rodada por limite de memória da cidade, em MB (alterne para comparar)
# Fecha o menu e o reabre no fim. Usa cópias das opções e outra pasta de salvamentos. Cada rodada leva ~2 min.
# Variáveis: DADOS (pasta do jogo), BIN (executável), DIST (metros), PASTA (onde ficam os registros)
set -uo pipefail
DADOS=${DADOS:-/media/JOGOS/nativos/revc}
BIN=${BIN:-/opt/btv9/revc/reVC}
DIST=${DIST:-3900}
PASTA=${PASTA:-/tmp/btv9-revc-bench}
temp() { cat /sys/class/thermal/thermal_zone0/temp; }
[ -d "$DADOS/models" ] || { echo "Dados do jogo não encontrados em $DADOS"; exit 1; }
pgrep -x 'reVC|re3|retroarch|kodi.bin|mpv' >/dev/null && { echo "Há um jogo ou vídeo aberto; teste cancelado."; exit 1; }
menu=; for m in emulationstation btv9-launcher; do systemctl is-active -q $m && menu=$m; done
fim() { pkill -x "$(basename "$BIN")"; [ -n "$menu" ] && systemctl start "$menu"; }
trap fim EXIT; trap 'exit 1' INT TERM HUP
[ -n "$menu" ] && systemctl stop "$menu"
. /opt/btv9/gpu-env.sh
mkdir -p "$PASTA"; chmod 755 "$PASTA"
n=0
for mb in "${@:-40}"; do
  n=$((n+1)); d="$PASTA/$n-${mb}MB"; rm -rf "$d"; mkdir -p "$d/userfiles"
  for f in "$DADOS"/*; do
    case "${f##*/}" in reVC.ini|userfiles) ;; *) ln -s "$f" "$d/";; esac
  done
  [ -f "$DADOS/reVC.ini" ] && cp "$DADOS/reVC.ini" "$d/"
  chown -R user:user "$d"
  for _ in $(seq 60); do [ "$(temp)" -le 68000 ] && break; sleep 1; done
  sync; echo 3 > /proc/sys/vm/drop_caches
  t=$(temp)
  ( cd "$d" && timeout -k 5 200 runuser -u user -- env HOME=/home/user SDL_VIDEODRIVER=kmsdrm \
      LD_PRELOAD=/opt/btv9/btv9-opaque.so LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}" GBM_BACKENDS_PATH="${GBM_BACKENDS_PATH:-}" \
      BTV9_ALTURA=0 BTV9_KMS_HEIGHT=360 BTV9_STREAM_MB="$mb" BTV9_BENCH=1 BTV9_BENCH_DIST="$DIST" \
      stdbuf -oL "$BIN" > "$d/jogo.log" 2>&1 )
  rc=$?
  echo "== limite de $mb MB | $((t/1000)) -> $(($(temp)/1000)) °C | saída $rc"
  grep -a '^BTV9_BENCH:' "$d/jogo.log" || echo "sem resultado: o jogo não chegou ao fim da rota (ver $d/jogo.log)"
done
