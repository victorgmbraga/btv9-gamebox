#!/bin/bash
# Compila o GTA2 nativo (port do gta2-browser, branch native-multiplayer: motor gta2_re com SDL2 e OpenGL ES 2) e,
# com --deploy, instala em /opt/btv9/gta2.
#   ./build-gta2.sh            só compila
#   ./build-gta2.sh --deploy   compila e instala no aparelho (BTV9_HOST)
# Os dados do jogo vêm do instalador gratuito de 2004 (Rockstar Classics): ver docs/05-jogos-nativos.md.
. "$(dirname "$0")/common.sh"
COMMIT=1727187676d4fe8ae499abb3d99899cfeaa8a651
UPSTREAM=02de8be
SRC="$WORK/src/gta2"
DEST=/opt/btv9/gta2
[ -d "$SRC/.git" ] || git init -q "$SRC"
if [ "$(git -C "$SRC" rev-parse -q --verify HEAD || true)" != "$COMMIT" ]; then
  git -C "$SRC" fetch -q --depth 1 https://github.com/cdeletre/gta2-browser.git "$COMMIT"
  git -C "$SRC" checkout -q --detach FETCH_HEAD
fi
[ -d "$SRC/research/gta2_re/.git" ] || git clone -q https://github.com/CriminalRETeam/gta2_re "$SRC/research/gta2_re"
git -C "$SRC/research/gta2_re" checkout -q "$UPSTREAM"
need_docker
# o script do projeto usa clang (os patches do motor dependem dele) e se relança no Docker se não achar /.dockerenv
run_build -e GTA2_IN_CONTAINER=1 btv9-build bash -c '
  set -e
  apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
    clang lld llvm ninja-build curl bzip2 file binutils >/dev/null
  # injeta -mcpu=cortex-a53 na compilação sem alterar as flags obrigatórias do motor gta2_re
  mkdir -p /tmp/a53-bin
  for b in clang clang++; do
    # heredoc sem aspas simples: este bloco inteiro já está entre aspas simples
    cat > "/tmp/a53-bin/$b" <<EOF
#!/bin/sh
case " \$* " in *" -c "*|*" -S "*) exec /usr/bin/$b -mcpu=cortex-a53 "\$@";; *) exec /usr/bin/$b "\$@";; esac
EOF
    chmod +x "/tmp/a53-bin/$b"
  done
  export PATH=/tmp/a53-bin:$PATH
  cd /work/src/gta2
  ./scripts/build_native.sh --preset release -j "$(nproc)"
'
echo "OK: $SRC/build/native/release/dist/"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  ( cd "$SRC" && tar -czf - -C build/native/release/dist gta2.aarch64 -C "$SRC/packaging/portmaster/gta2" tools ) |
    ssh "${SSHOPTS[@]}" "$BTV9_HOST" "mkdir -p $DEST && tar xzf - --no-same-owner -C $DEST &&
      { ! ldd $DEST/gta2.aarch64 | grep 'not found'; } && chown -R root:root $DEST && echo instalado"
fi
