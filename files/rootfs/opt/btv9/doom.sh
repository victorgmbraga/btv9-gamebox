#!/bin/sh
# BTV9: abre um WAD no dsda-doom. Uso: doom.sh <arquivo.wad>
# Os jogos completos (Doom, Heretic, Hexen, HacX, Freedoom) abrem sozinhos. O resto são fases extras, que precisam do jogo
# de base na mesma pasta: a lista abaixo diz qual; o que não está nela abre sobre o Doom II. O tipo gravado no arquivo
# (IWAD/PWAD) não serve para isso: vários pacotes de fases se declaram IWAD.
ROM="$1"
DIR="$(dirname "$ROM")"
EXTRA="$DIR/.extra"   # complementos que não aparecem no menu
# sem os WADs comerciais, o Freedoom serve de base
D1="$DIR/doom.wad"; [ -f "$D1" ] || D1="$DIR/freedoom1.wad"
D2="$DIR/doom2.wad"; [ -f "$D2" ] || D2="$DIR/freedoom2.wad"

cd "$HOME" || exit 1
doom() { exec /usr/games/dsda-doom -iwad "$@" -vidmode software -fullscreen -width 640 -height 400; }
case "$(basename "$ROM" | tr '[:upper:]' '[:lower:]')" in
  doom.wad|doom2.wad|tnt.wad|plutonia.wad|heretic.wad|hexen.wad|hacx.wad|freedoom1.wad|freedoom2.wad|freedm.wad)
    doom "$ROM" ;;
  blasphem.wad) doom "$DIR/heretic.wad" -file "$ROM" ;;
  hexdd.wad)    doom "$DIR/hexen.wad" -file "$ROM" ;;
  chex2.wad)    doom "$D1" -file "$DIR/chex.wad" "$ROM" ;;
  sigil.wad)
    if [ -f "$EXTRA/sigil_shreds.wad" ]; then doom "$D1" -file "$ROM" "$EXTRA/sigil_shreds.wad"   # a trilha sonora dele
    else doom "$D1" -file "$ROM"; fi ;;
  lost_episodes.wad) doom "$D1" -file "$ROM" "$EXTRA/jptr_fix.wad" ;;
  sewers.wad)   doom "$D1" -file "$ROM" -warp 3 1 ;;
  chex.wad|rekkr.wad|dbimpact.wad|neis.wad|deathless.wad|kickdm.wad) doom "$D1" -file "$ROM" ;;
  *)            doom "$D2" -file "$ROM" ;;
esac
