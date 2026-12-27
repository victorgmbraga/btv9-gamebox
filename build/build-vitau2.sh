#!/bin/bash
# Compila o VitaU2 (motor aberto de Need for Speed Underground 2 para PS Vita, em Rust) para o BTV9 e, com --deploy,
# instala em /opt/btv9/nfsu2.
#   ./build-vitau2.sh                  só compila (resultado em work/build/vitau2/; ~10 min na primeira vez)
#   ./build-vitau2.sh --deploy         compila e instala no aparelho (BTV9_HOST)
#   ./build-vitau2.sh --mapas PASTA    prepara os mapas da SUA cópia instalada do jogo (PC, versão 1.2) em
#                                      work/build/vitau2/NFSU2PORT. Uso e cópia para o cartão: docs/05-jogos-nativos.md
# O jogo em Rust fica quase intacto. build/vitau2/ é um "PS Vita de mentira": sceGxm em OpenGL ES 2, e tela, som, controle,
# teclado e fonte em SDL2 e FreeType. patch.py faz os poucos ajustes nos fontes do VitaU2 e do vita2d.
# Licença: o VitaU2 é GPL-3.0-or-later, e build/vitau2/ também (o resto do repositório é MIT).
. "$(dirname "$0")/common.sh"
VITAU2=5172ce60e6453e38406c18b37eb966190dbe0f07        # 0.92.3
VITA2D=7b59ed181ebe54191d7ae786f9f2e78fb7a3ddaa
HEADERS=9bd9a56e151a12ed6b4040590317e351e7d1fcf9
SRC="$WORK/src/vitau2"
OUT="$WORK/build/vitau2"
DEST=/opt/btv9/nfsu2
MAPAS=""
if [ "${1:-}" = "--mapas" ]; then
  MAPAS="$(cd "${2:?uso: --mapas PASTA-DO-JOGO}" && pwd)"
  [ -f "$MAPAS/TRACKS/L4RA.BUN" ] || { echo "Não achei TRACKS/L4RA.BUN em $MAPAS"; exit 1; }
fi

baixa() {  # pasta endereço commit
  git init -q "$SRC/$1"
  git -C "$SRC/$1" fetch -q --depth 1 "$2" "$3"
  git -C "$SRC/$1" checkout -q --detach FETCH_HEAD
}
if [ ! -f "$SRC/.pronto" ]; then
  rm -rf "$SRC/VitaU2" "$SRC/libvita2d" "$SRC/vita-headers"
  mkdir -p "$SRC"
  baixa VitaU2 https://github.com/badgerfromhell/VitaU2.git "$VITAU2"
  baixa libvita2d https://github.com/xerpi/libvita2d.git "$VITA2D"
  baixa vita-headers https://github.com/vitasdk/vita-headers.git "$HEADERS"
  python3 "$HERE/vitau2/patch.py" "$SRC/VitaU2" "$SRC/libvita2d"
  touch "$SRC/.pronto"
fi
# o vitasdk-sys só confere se as bibliotecas do SDK existem; as funções vêm da libbtv9.so
STUBS="$SRC/fakesdk/arm-vita-eabi/lib"
mkdir -p "$OUT" "$STUBS" "$SRC"/cache/{target,registry,git}
for s in AppMgr Audio Audiodec Display KernelThreadMgr NetCtl Net Power Processmgr Sysmem Sysmodule; do
  printf '!<arch>\n' > "$STUBS/libSce${s}_stub.a"
done

if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
docker image inspect btv9-vitau2 >/dev/null 2>&1 ||
  docker build --platform linux/amd64 -t btv9-vitau2 -f "$HERE/docker/vitau2.Dockerfile" "$HERE/docker"
caixa() { docker run --platform linux/amd64 --rm -v "$SRC:/w" -v "$OUT:/o" -v "$HERE/vitau2:/c:ro" "$@"; }
cargo_build() {
  caixa -v "$SRC/cache/registry:/opt/cargo/registry" -v "$SRC/cache/git:/opt/cargo/git" -w /w/VitaU2 \
    -e CARGO_TARGET_DIR=/w/cache/target -e VITASDK=/w/fakesdk -e BTV9_LIB=/o \
    -e CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER=aarch64-linux-gnu-gcc \
    -e CC_aarch64_unknown_linux_gnu=aarch64-linux-gnu-gcc \
    -e CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_RUSTFLAGS="-C target-cpu=cortex-a53" \
    -e CARGO_PROFILE_RELEASE_INCREMENTAL=true -e CARGO_PROFILE_RELEASE_CODEGEN_UNITS=64 -e CARGO_PROFILE_RELEASE_TRIM_PATHS=none \
    btv9-vitau2 cargo build --release --locked "$@" 2>&1 | { grep -vE '^warning|^\.\.\.|^ +(\||=|-->)|^ *[0-9]+ +\||^$' || true; }
}

if [ -n "$MAPAS" ]; then
  cargo_build --bin cookall
  V=$(sed -n 's/.*COOKED_RECORD_DIRECTORY.*"\/cooked\/\(v[0-9]*\)".*/\1/p' "$SRC/VitaU2/src/record_cook.rs")
  mkdir -p "$OUT/NFSU2PORT/cooked/$V"
  for r in A B C D F G; do
    [ -f "$MAPAS/TRACKS/STREAML4R$r.BUN" ] || { echo "região $r: não está nesta cópia"; continue; }
    echo "região $r: $(caixa -v "$MAPAS:/jogo:ro" btv9-vitau2 /w/cache/target/release/cookall "/jogo/TRACKS/L4R$r.BUN" \
      "/jogo/TRACKS/STREAML4R$r.BUN" /jogo "/o/NFSU2PORT/cooked/$V" --jobs 4 | grep '^done')"
  done
  echo "OK: $OUT/NFSU2PORT"
  exit 0
fi

caixa btv9-vitau2 sh /c/build-c.sh 2>&1 | { grep -E 'error' && exit 1 || true; }
cargo_build --target aarch64-unknown-linux-gnu --bin nfsu2-vita
install -m 755 "$SRC/cache/target/aarch64-unknown-linux-gnu/release/nfsu2-vita" "$OUT/"
echo "OK: $OUT/nfsu2-vita e $OUT/libbtv9.so"

if [ "${1:-}" = "--deploy" ]; then
  need_box
  ssh_box "mkdir -p /tmp/vitau2"
  scp_box "$OUT/nfsu2-vita" "$OUT/libbtv9.so" "$BTV9_HOST:/tmp/vitau2/"
  # os dois andam juntos; "ux0:data" (caminho do Vita) é um atalho para o cartão, que não aceita ":" no nome
  ssh_box "set -e; cd /tmp/vitau2; if LD_LIBRARY_PATH=. ldd ./nfsu2-vita | grep 'not found'; then exit 1; fi; mkdir -p $DEST
    for f in libbtv9.so nfsu2-vita; do [ ! -f $DEST/\$f ] || cp -a $DEST/\$f $DEST/\$f.prev; install -m 755 \$f $DEST/.novo; mv $DEST/.novo $DEST/\$f; done
    ln -sfn /media/JOGOS/nativos/nfsu2/data '$DEST/ux0:data'; rm -r /tmp/vitau2; echo instalado"
fi
