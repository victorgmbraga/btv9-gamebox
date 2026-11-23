#!/bin/bash
# Compila o CatTube (app de YouTube para TV, Rust, licença MIT) para o BTV9 e, com --deploy, instala em
# /opt/btv9/cattube.
#   ./build-cattube.sh            só compila
#   ./build-cattube.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# Compilação cruzada x86_64 → aarch64 num Debian 13: o Rust sob qemu levaria horas. O patch baixa o Deno ARM64, prefere
# vídeo de até 30 quadros/s, faz a tecla Voltar do controle remoto funcionar no player (GO_BACK no mpv) e deixa a
# interface em preto, sem imagem de fundo, transparência, sombras e brilhos.
. "$(dirname "$0")/common.sh"
COMMIT=ea7344fbe74665dc9a16b58f0530157b1100d429
SRC="$WORK/src/CatTube"
DEST=/opt/btv9/cattube
if [ ! -d "$SRC/.git" ]; then
  git init -q "$SRC"
  git -C "$SRC" fetch -q --depth 1 https://github.com/coderastic/CatTube.git "$COMMIT"
  git -C "$SRC" checkout -q FETCH_HEAD
  git -C "$SRC" apply "$HERE/patches/cattube-btv9.patch"
fi
need_docker
docker run --platform linux/amd64 --rm -v "$WORK:/work" -e CARGO_HOME=/work/cache/cargo -e RUSTUP_HOME=/work/cache/rustup \
  docker.io/library/debian:trixie bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive PATH=/work/cache/cargo/bin:$PATH
  apt-get update -qq && apt-get install -y -qq curl ca-certificates gcc gcc-aarch64-linux-gnu pkg-config >/dev/null
  command -v rustup >/dev/null || curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal --no-modify-path
  rustup toolchain install stable --profile minimal >/dev/null 2>&1
  rustup target add aarch64-unknown-linux-gnu --toolchain stable
  cd /work/src/CatTube
  export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER=aarch64-linux-gnu-gcc CC_aarch64_unknown_linux_gnu=aarch64-linux-gnu-gcc
  export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_RUSTFLAGS="-C target-cpu=cortex-a53"
  cargo +stable build --release --locked --target aarch64-unknown-linux-gnu
'
BIN="$SRC/target/aarch64-unknown-linux-gnu/release/cattube"
echo "OK: $BIN"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  tar -C "$SRC" -czf - --transform 's,^target/aarch64-unknown-linux-gnu/release/,,' \
    target/aarch64-unknown-linux-gnu/release/cattube assets |
    ssh "${SSHOPTS[@]}" "$BTV9_HOST" "rm -rf $DEST.novo && mkdir -p $DEST.novo && tar xzf - --no-same-owner -C $DEST.novo &&
    { ! ldd $DEST.novo/cattube | grep 'not found'; } && rm -rf $DEST.prev && { [ ! -d $DEST ] || mv $DEST $DEST.prev; } &&
    mv $DEST.novo $DEST && chown -R root:root $DEST && echo instalado"
fi
