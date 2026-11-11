#!/bin/bash
# Compila núcleos libretro para o B9 (os do Debian não têm todos, ou vêm sem recursos como CHD).
#   ./build-cores.sh pcsx_rearmed fbneo            compila (resultado em work/build/cores/)
#   ./build-cores.sh all                           compila todos da lista
#   ./build-cores.sh --deploy pcsx_rearmed         compila e envia ao aparelho (BTV9_HOST)
#   ./build-cores.sh --rollback fbneo              volta o núcleo anterior no aparelho
# Para atualizar o código: apague work/src/cores/<nome>.
. "$(dirname "$0")/common.sh"
DEST=/usr/local/lib/libretro

# nome -> "repositório|commit fixo (vazio = mais novo)|pasta do Makefile|argumentos do make"
LIST="pcsx_rearmed fbneo mame2003 mame2003_plus stella mednafen_pce_fast genesis_plus_gx nxengine tyrquake ecwolf"
core_info() {
  case "$1" in
    pcsx_rearmed)      echo "https://github.com/libretro/pcsx_rearmed.git||.|-f Makefile.libretro";;
    fbneo)             echo "https://github.com/libretro/FBNeo.git||src/burner/libretro|";;
    mame2003)          echo "https://github.com/libretro/mame2003-libretro.git||.|";;
    mame2003_plus)     echo "https://github.com/libretro/mame2003-plus-libretro.git||.|";;
    stella)            echo "https://github.com/stella-emu/stella.git||src/os/libretro|";;
    mednafen_pce_fast) echo "https://github.com/libretro/beetle-pce-fast-libretro.git||.|";;
    genesis_plus_gx)   echo "https://github.com/libretro/Genesis-Plus-GX.git||.|-f Makefile.libretro";;
    nxengine)          echo "https://github.com/libretro/nxengine-libretro.git||.|";;
    tyrquake)          echo "https://github.com/libretro/tyrquake.git||.|";;
    # ecwolf: o código mais novo (ago/2026) quebra os menus; cdba5cd (abr/2026) funciona
    ecwolf)            echo "https://github.com/libretro/ecwolf.git|cdba5cd|src/libretro|";;
  esac
}

MODE=build
case "${1:-}" in --deploy) MODE=deploy; shift;; --rollback) MODE=rollback; shift;; esac
[ "${1:-}" = all ] && set -- $LIST
[ $# -gt 0 ] || { echo "Núcleos: $LIST (ou all)"; exit 1; }

if [ $MODE = rollback ]; then
  for c in "$@"; do
    ssh_box "cd $DEST && [ -f ${c}_libretro.so.prev ] && mv ${c}_libretro.so.prev ${c}_libretro.so && echo '$c: versão anterior restaurada'"
  done
  exit
fi

need_docker
mkdir -p "$WORK/src/cores" "$WORK/build/cores"
for c in "$@"; do
  [ -n "$(core_info "$c")" ] || { echo "Núcleo desconhecido: $c"; exit 1; }
  IFS='|' read -r repo rev dir args <<< "$(core_info "$c")"
  if [ ! -d "$WORK/src/cores/$c" ]; then
    if [ -n "$rev" ]; then git clone "$repo" "$WORK/src/cores/$c" && git -C "$WORK/src/cores/$c" checkout -q "$rev"
    else git clone --depth 1 "$repo" "$WORK/src/cores/$c"; fi
    git -C "$WORK/src/cores/$c" submodule update --init --recursive --depth 1
  fi
  echo "== compilando $c"
  run_build btv9-build bash -c "
    set -e
    cd /work/src/cores/$c/$dir
    make $args -j\$(nproc)
    strip -o /work/build/cores/${c}_libretro.so ${c}_libretro.so
  "
  # ECWolf precisa do ecwolf.pk3 (zip de wadsrc/static) junto dos dados do jogo
  [ $c = ecwolf ] && ( cd "$WORK/src/cores/ecwolf/wadsrc/static" && rm -f "$WORK/build/cores/ecwolf.pk3" && zip -qr -X "$WORK/build/cores/ecwolf.pk3" . )
  git -C "$WORK/src/cores/$c" rev-parse --short HEAD > "$WORK/build/cores/$c.commit"
  echo "OK: $WORK/build/cores/${c}_libretro.so ($(cat "$WORK/build/cores/$c.commit"))"

  if [ $MODE = deploy ]; then
    scp_box "$WORK/build/cores/${c}_libretro.so" "$BTV9_HOST:$DEST/${c}_libretro.so.new"
    scp_box "$WORK/build/cores/$c.commit" "$BTV9_HOST:$DEST/$c.commit"
    ssh_box "cd $DEST && ldd ${c}_libretro.so.new | grep 'not found' && { echo 'faltam bibliotecas, abortado'; rm ${c}_libretro.so.new; exit 1; }
      [ -f ${c}_libretro.so ] && cp -a ${c}_libretro.so ${c}_libretro.so.prev; mv ${c}_libretro.so.new ${c}_libretro.so && echo '$c enviado'
      # o RetroArch só lê as informações do núcleo (ex.: suporte a salvamento) na pasta de núcleos dele
      U=\$(getent passwd 1000 | cut -d: -f1); C=\$(getent passwd 1000 | cut -d: -f6)/.config/retroarch/cores
      mkdir -p \$C && ln -sfn $DEST/${c}_libretro.so \$C/${c}_libretro.so && chown -h \$U:\$U \$C/${c}_libretro.so"
  fi
done
