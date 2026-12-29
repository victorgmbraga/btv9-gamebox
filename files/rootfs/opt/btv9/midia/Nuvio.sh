#!/bin/sh
# Filmes e séries (Nuvio Legacy, build/build-nuvio.sh) direto na tela: interface em 1080p a 60 quadros/s e vídeo em
# 1080p pelo decodificador do aparelho, num plano atrás dela. Para a interface em 720p, ponha BTV9_KMS_HEIGHT=720 no
# export abaixo. Sair: Voltar duas vezes na tela inicial, segurar o botão
# Xbox 5 s (8BitDo: 1,5 s) ou o Home do controle remoto 3 s.
# Complementos (protocolo do Stremio): ~/.local/share/nuvio/addons.txt, uma linha "nome<TAB>endereço" para cada um.
# Registro para depurar: criar o arquivo ~/.local/share/nuvio/registrar (grava em /tmp/nuvio.log).
. /opt/btv9/gpu-env.sh
N=/opt/btv9/nuvio
export NUVIO_DADOS="$HOME/.local/share/nuvio" NUVIO_LOCALE=pt-BR NUVIO_GPU_NIVEL=2
export SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH="$N/lib:$LD_LIBRARY_PATH"
umask 077
mkdir -p "$NUVIO_DADOS" && cd "$HOME" || exit 1
LOG=/dev/null; [ -e "$NUVIO_DADOS/registrar" ] && LOG=/tmp/nuvio.log
# o app só entende teclado: o padteclas.py faz o controle mandar as teclas do controle remoto
/usr/bin/python3 /opt/btv9/padteclas.py & PADTECLAS=$!
trap 'kill $PADTECLAS 2>/dev/null' EXIT
"$N/nuvio" "$N/art" > "$LOG" 2>&1
