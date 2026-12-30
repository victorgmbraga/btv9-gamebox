#!/bin/bash
# Compila Super Mario World, Super Metroid ou Zelda: A Link to the Past (ports em C do snesrev, MIT) e, com --deploy, instala no
# aparelho (BTV9_HOST) em /opt/btv9/smw, /opt/btv9/sm ou /opt/btv9/zelda3.
#   ./build-snesrev.sh smw    ROM [--deploy]     Super Mario World (americana, SHA-1 6b47bb75d16514b6a476aa0c73a683a2a4c18765)
#   ./build-snesrev.sh zelda3 ROM [--deploy]     Zelda (americana, SHA-1 6d4f10a8b10e10dbe624cb23cf03b88bb8252973)
#   ./build-snesrev.sh sm         [--deploy]     Super Metroid: o jogo lê a ROM do cartão (docs/05-jogos-nativos.md)
# Em smw e zelda3 a ROM só serve para gerar o arquivo de dados; sem ela, o script compila o programa e mantém os dados instalados.
# Esse arquivo leva conteúdo do cartucho: é só para uso próprio, não distribua. Compilação cruzada x86_64 -> ARM64 (~1 min).
. "$(dirname "$0")/common.sh"
JOGO="${1:-}"; shift || true
ROM=; [ "${1:-}" = "" ] || [ "${1:-}" = "--deploy" ] || { ROM="$(realpath "$1")"; shift; }
[ -z "$ROM" ] || [ -f "$ROM" ] || { echo "ROM não encontrada: $ROM"; exit 1; }
FLAGS="-O2 -mcpu=cortex-a53"
# opções de fábrica do projeto com os ajustes do BTV9: tela cheia, desenho pela GPU e som sem falhas
INI='s/^Fullscreen = 0/Fullscreen = 1/; s/^AudioSamples = .*/AudioSamples = 1024/'
case "$JOGO" in
  smw)    COMMIT=3697aa82d4ca2428f735bab57605112bc7f1a6e6; FLAGS="$FLAGS -fno-strict-aliasing"
          EXTRAIR='python3 assets/restool.py --no-include-rom -r /rom'
          INI="$INI; s/^NoSpriteLimits = .*/&\nOutputMethod = SDL/";;
  sm)     COMMIT=578f90b3cc49557bb70060ad033bb90b8cf8ac50; FLAGS="$FLAGS -fno-strict-aliasing"; EXTRAIR=;;
  zelda3) COMMIT=45a149d8b4bb8098f53d1009f76e76e7d8b79bbf
          EXTRAIR='python3 assets/restool.py --extract-from-rom -r /rom'
          # 16:9, troca de item no L/R, abertura que pode ser pulada, máximos em amarelo e correções de defeitos do original
          INI="$INI; s/^ExtendedAspectRatio = .*/ExtendedAspectRatio = 16:9/; s/^(ItemSwitchLR|SkipIntroOnKeypress|ShowMaxItemsInYellow|MiscBugFixes) = 0/\1 = 1/";;
  *) sed -n '2,8p' "$0"; exit 1;;
esac
SRC="$WORK/src/$JOGO"
OUT="$WORK/build/$JOGO"
DEST="/opt/btv9/$JOGO"
baixar "$SRC" "https://github.com/snesrev/$JOGO.git" "$COMMIT"
mkdir -p "$OUT"
cruzado -e CFLAGS="$FLAGS" -w "/work/src/$JOGO" btv9-cruzado bash -c "
  set -e
  make -s clean_obj && make -s -j\$(nproc) CC=aarch64-linux-gnu-gcc $JOGO
  aarch64-linux-gnu-strip -o /work/build/$JOGO/$JOGO $JOGO"
sed -E "$INI" "$SRC/$JOGO.ini" > "$OUT/$JOGO.ini"
if [ -n "$ROM" ] && [ -n "$EXTRAIR" ]; then
  cruzado -v "$ROM:/rom:ro" -w "/work/src/$JOGO" btv9-cruzado $EXTRAIR
  mv "$SRC/${JOGO}_assets.dat" "$OUT/"
fi
echo "OK: $OUT/$JOGO"

if [ "${1:-}" = "--deploy" ]; then
  instalar "$OUT/$JOGO" "$DEST"
  scp_box "$OUT/$JOGO.ini" "$BTV9_HOST:$DEST/$JOGO.ini"    # opções de quem abre pela primeira vez
  if [ -f "$OUT/${JOGO}_assets.dat" ]; then scp_box "$OUT/${JOGO}_assets.dat" "$BTV9_HOST:$DEST/"
  elif [ -n "$EXTRAIR" ]; then ssh_box "[ -f $DEST/${JOGO}_assets.dat ]" || echo "Falta o arquivo de dados: rode de novo com a sua ROM."; fi
fi
