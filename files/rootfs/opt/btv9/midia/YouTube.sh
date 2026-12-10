#!/bin/sh
# YouTube (app CatTubeLite) direto na tela (build/build-cattube.sh). O app só abre em Wayland ou X11: o cage é um
# compositor mínimo de uma janela, com acesso à tela e aos controles pelo seatd. Renderizador OpenGL: a Mali-450 não
# tem Vulkan. Sair: Voltar na tela inicial do app, segurar o botão Xbox 5 s (8BitDo: 1,5 s) ou o Home do controle
# remoto 3 s. O app só entende teclado: o padteclas.py faz o controle mandar as teclas do controle remoto.
. /opt/btv9/gpu-env.sh
export LIBSEAT_BACKEND=seatd WLR_RENDERER=gles2
export CATTUBE_RENDERER=glow CATTUBE_DATA=/opt/btv9/cattube/assets MPV_HOME=/opt/btv9/cattube-mpv
# padrão para este aparelho: H.264 em 1080p (o máximo da compilação; perde ~12% dos quadros, 720p não perde nenhum) e
# buffer enxuto de 32 MiB (alinhado ao padrão tight_memory do CatTubeLite para 1 GB de RAM)
C="$HOME/.config/cattube/settings.conf"
if [ ! -f "$C" ]; then
  mkdir -p "${C%/*}"
  printf 'max_height=1080\ncodec=avc\nhdr=false\nbuffer=32\nregion=BR\n' > "$C"
fi
XDG_RUNTIME_DIR=$(mktemp -d /tmp/cattube.XXXXXX)
export XDG_RUNTIME_DIR
/usr/bin/python3 /opt/btv9/padteclas.py & PADTECLAS=$!
# watchdog do decodificador só roda enquanto o YouTube estiver aberto (zero RAM e zero polling nos jogos/Kodi)
/usr/bin/python3 -I /opt/btv9/cattube-watchdog.py & WD=$!
trap 'kill $PADTECLAS $WD 2>/dev/null; rm -rf "$XDG_RUNTIME_DIR"' EXIT
# o cage abre no modo preferido da TV (4K): passa para o 1080p do menu antes de abrir o app (que desenha a 1,5x)
cd "$HOME" && /usr/bin/cage -- /bin/sh -c 'wlr-randr --output HDMI-A-1 --mode 1920x1080@60 || true; exec /opt/btv9/cattube/cattube'
