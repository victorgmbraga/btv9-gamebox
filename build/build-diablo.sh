#!/bin/bash
# Baixa o DevilutionX (Diablo e Hellfire) e, com --deploy, instala em /opt/btv9/devilutionx. Nada é compilado: o pacote ARM64 oficial
# roda no Debian 13 e dá conta do jogo.
#   ./build-diablo.sh            só baixa e confere
#   ./build-diablo.sh --deploy   baixa e instala no aparelho (BTV9_HOST)
# Os dados saem da SUA cópia do jogo: ver docs/05-jogos-nativos.md.
. "$(dirname "$0")/common.sh"
VERSAO=1.5.5
SHA256=71f34342cd750dc6dec1effefa250e90a5fe0f127e79d4c9c66f4d07706c3442
PACOTE="$WORK/src/devilutionx-$VERSAO-linux-aarch64.tar.xz"
OUT="$WORK/build/devilutionx"
DEST=/opt/btv9/devilutionx
[ -f "$PACOTE" ] || curl -fsSL --retry 2 -o "$PACOTE" \
  "https://github.com/diasurgical/DevilutionX/releases/download/$VERSAO/devilutionx-linux-aarch64.tar.xz"
echo "$SHA256  $PACOTE" | sha256sum -c --quiet || { rm -f "$PACOTE"; exit 1; }
rm -rf "$OUT" && mkdir -p "$OUT"
tar -xJf "$PACOTE" -C "$OUT" --exclude='*.deb' --exclude='*.rpm'
echo "OK: $OUT/devilutionx ($VERSAO)"

if [ "${1:-}" = "--deploy" ]; then
  ssh_box "mkdir -p $DEST"
  scp_box "$OUT"/*.txt "$OUT/devilutionx.mpq" "$BTV9_HOST:$DEST/"
  instalar "$OUT/devilutionx" "$DEST"
fi
