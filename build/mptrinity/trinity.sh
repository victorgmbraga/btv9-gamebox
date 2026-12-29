#!/bin/bash
# (no contêiner, na pasta do mario-party-trinity-recomp) Monta os três jogos com a camada do BTV9: o tools/build.sh do
# próprio projeto, com outra pasta por arquitetura, as ferramentas do LLVM (servem a ARM64) e esta camada nos três.
#   trinity.sh <arm|x86> <pasta da camada> <cabeçalhos do mupen64plus>      (x86: só para testar no computador)
set -euo pipefail
export ARCH=$1 BTV9=$2 API=$3 EXTRA=""
git config --global --add safe.directory '*'
mkdir -p build/host
if [ "$ARCH" = arm ]; then
  # As duas ferramentas que o CMake chama durante a compilação rodam aqui, não no aparelho
  mp3=lib/mario-party-3-recomp
  (cd $mp3 && bash tools/build_n64recomp.sh -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache) > build/host/n64recomp.log 2>&1
  ln -sf "$PWD/$mp3/build/n64recomp/N64Recomp" build/host/N64RecompCLI
  [ -x build/host/file_to_c ] || g++ -O2 -o build/host/file_to_c $mp3/lib/rt64/src/tools/file_to_c/file_to_c.cpp
  export PATH="$PATH:$PWD/build/host"
  EXTRA="-DCMAKE_TOOLCHAIN_FILE=$BTV9/arm64.cmake -DBTV9_FILE_TO_C=$PWD/build/host/file_to_c"
fi
objcopy() { llvm-objcopy "$@"; }; nm() { llvm-nm "$@"; }; size() { llvm-size "$@"; }
export -f objcopy nm size
sed -E -e '/^\[ -e \/usr\/local\/lib/,/exit 1; \}$/d' \
  -e '/^    -DCMAKE_PROJECT_TOP_LEVEL_INCLUDES/s/.*/    -DBTV9_M64P_API=$API -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld $EXTRA)/' \
  -e 's#build/combined([/ )"]|$)#build/$ARCH\1#g' -e 's#build/\$\{p\}_#build/$ARCH-${p}_#g' -e 's#build/\$p-#build/$ARCH-$p-#g' \
  -e 's#\$root/build/mp#$root/build/$ARCH-mp#g' \
  -e 's#"\$root/cmake/guest_natives.cmake"#"$root/cmake/guest_natives.cmake;$BTV9/btv9.cmake"#' \
  -e 's#INCLUDE="\$root/cmake/inject.cmake"#INCLUDE="$root/cmake/inject.cmake;$BTV9/btv9.cmake"#' \
  -e 's#^cd "\$\(dirname "\$0"\)/\.\."##' \
  -e '/^step "stage/,$d' tools/build.sh > build/$ARCH-build.sh
exec bash build/$ARCH-build.sh
