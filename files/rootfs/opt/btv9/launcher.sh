#!/bin/sh
# BTV9: mantém o launcher na tela e abre o que ele pedir. O launcher sai com 10 e deixa o comando em
# /run/btv9-launcher; enquanto o jogo roda ele não ocupa memória nem a tela, e volta quando o jogo termina.
. /opt/btv9/gpu-env.sh
export SDL_VIDEODRIVER=kmsdrm
V=${RUNTIME_DIRECTORY:-/run/btv9-launcher}
# parada pelo systemd (que avisa todos ao mesmo tempo): só termina depois de quem está na tela. Se este script, que é o
# dono do tty1, saísse antes, o kernel derrubaria o launcher no meio, sem devolver o teclado e o modo do console.
trap 'exit 0' TERM
agora() { read -r t _ < /proc/uptime; echo "${t%.*}"; }
# volume "Master" (softvol do /etc/asound.conf, que só existe depois do primeiro som) no máximo: quem regula é a TV
volume() {
  amixer -q sset Master 100% 2>/dev/null && return
  head -c 192 /dev/zero | aplay -q -D default -t raw -f S16_LE -r 48000 -c 2
  amixer -q sset Master 100%
}
while :; do
  r=0; /opt/btv9/launcher/btv9-launcher || r=$?
  case $r in
    10) ;;
    75) continue;;   # REINICIAR O MENU
    *) exit $r;;
  esac
  volume
  comando=$(cat "$V/comando"); inicio=$(agora); r=0
  if [ ! -f "$comando" ]; then sh -c "$comando" || r=$?   # com parâmetros
  elif [ -x "$comando" ]; then "$comando" || r=$?
  else sh "$comando" || r=$?; fi
  # terminou com erro assim que abriu: o launcher avisa na tela
  if [ $r -gt 0 ] && [ $r -lt 128 ] && [ $(($(agora) - inicio)) -lt 3 ]; then cp "$V/nome" "$V/erro"; fi
done
