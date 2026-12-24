#!/bin/bash
# Compila o CatTube (app de YouTube para TV, Rust, licença MIT) para o BTV9 e, com --deploy, instala em
# /opt/btv9/cattube.
#   ./build-cattube.sh            só compila
#   ./build-cattube.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# Compilação cruzada x86_64 → aarch64 num Debian 13: o Rust sob qemu levaria horas. Usa o fork Loveseat (antes CatTubeLite), feito
# para aparelhos fracos, fixado no commit abaixo: para atualizar o app, troque o COMMIT.
# Nome e logotipo próprios, só para uso pessoal (nunca vão para o repositório: local/ é ignorado pelo git):
#   local/cattube/nome.txt   nome no app (ou CATTUBE_NAME)
#   local/cattube/logo.png   logotipo no app: PNG transparente com 256 px de altura ou mais (ou CATTUBE_LOGO)
#   local/cattube/menu.png   imagem à direita da lista do EmulationStation (até 640x576), instalada pelo --deploy
# Resolução máxima do app (CATTUBE_MAX_HEIGHT, padrão 1080): a tela do YouTube é 1080p e a Mali-450 não acompanha mais
# que isso. O app só oferece essa e as menores (sem "Melhor"), e uma configuração salva acima dela vira 1080p.
# H.264 a 60 quadros/s até CATTUBE_AVC60_HEIGHT (padrão 1080), com o player do build-mpv.sh; o YouTube.sh baixa no Wi-Fi.
. "$(dirname "$0")/common.sh"
COMMIT=3f2ba41db162b0249bd183c75656ccd04e4f9e92
SRC="$WORK/src/Loveseat-app"
DEST=/opt/btv9/cattube
MARCA="$(cd "$HERE/.." && pwd)/local/cattube"
MAX_HEIGHT="${CATTUBE_MAX_HEIGHT:-1080}"
CODECS="${CATTUBE_CODECS:-avc,vp9}"
AVC60_HEIGHT="${CATTUBE_AVC60_HEIGHT:-1080}"
NOME="${CATTUBE_NAME:-$(cat "$MARCA/nome.txt" 2>/dev/null || true)}"
LOGO="${CATTUBE_LOGO:-$MARCA/logo.png}"
# o contêiner só enxerga $WORK: o logotipo vai para lá
rm -f "$WORK/build/cattube-logo.png"
if [ -f "$LOGO" ]; then cp "$LOGO" "$WORK/build/cattube-logo.png"; LOGO_CT=/work/build/cattube-logo.png; else LOGO_CT=; fi
[ -d "$SRC/.git" ] || git init -q "$SRC"
if [ "$(git -C "$SRC" rev-parse -q --verify HEAD || true)" != "$COMMIT" ]; then
  git -C "$SRC" fetch -q --depth 1 https://github.com/victorgmbraga/Loveseat.git "$COMMIT"
  git -C "$SRC" checkout -q --detach FETCH_HEAD
fi
if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
docker run --platform linux/amd64 --rm -v "$WORK:/work" -e CARGO_HOME=/work/cache/cargo -e RUSTUP_HOME=/work/cache/rustup \
  -e CATTUBE_NAME="$NOME" -e CATTUBE_LOGO="$LOGO_CT" -e CATTUBE_MAX_HEIGHT="$MAX_HEIGHT" -e CATTUBE_CODECS="$CODECS" \
  -e CATTUBE_AVC60_HEIGHT="$AVC60_HEIGHT" \
  docker.io/library/debian:trixie bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive PATH=/work/cache/cargo/bin:$PATH
  apt-get update -qq && apt-get install -y -qq curl ca-certificates gcc gcc-aarch64-linux-gnu pkg-config >/dev/null
  command -v rustup >/dev/null || curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal --no-modify-path
  rustup toolchain install stable --profile minimal >/dev/null 2>&1
  rustup target add aarch64-unknown-linux-gnu --toolchain stable
  cd /work/src/Loveseat-app
  export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER=aarch64-linux-gnu-gcc CC_aarch64_unknown_linux_gnu=aarch64-linux-gnu-gcc
  export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_RUSTFLAGS="-C target-cpu=cortex-a53"
  cargo +stable build --release --locked --target aarch64-unknown-linux-gnu
'
BIN="$SRC/target/aarch64-unknown-linux-gnu/release/cattube"
echo "OK: $BIN (nome: ${NOME:-CatTube}, logotipo: $([ -n "$LOGO_CT" ] && echo próprio || echo do app), até ${MAX_HEIGHT}p)"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  tar -C "$SRC" -czf - --transform 's,^target/aarch64-unknown-linux-gnu/release/,,' \
    target/aarch64-unknown-linux-gnu/release/cattube assets |
    ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xzf - --no-same-owner -C $DEST.novo &&
    { ! ldd $DEST.novo/cattube | grep 'not found'; } && rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado"
  if [ -f "$MARCA/menu.png" ]; then
    ssh_box "mkdir -p /opt/btv9/midia/media"
    scp_box "$MARCA/menu.png" "$BTV9_HOST:/opt/btv9/midia/media/YouTube.png"
  fi
fi
