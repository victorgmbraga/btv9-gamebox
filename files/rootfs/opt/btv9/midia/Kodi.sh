#!/bin/sh
# Kodi (TV e mídia) direto na tela, sem ambiente gráfico (GBM + GLES2 na Mali-450).
# Sair pelo menu de energia do Kodi (ou segurar o botão Xbox 5 s) volta ao EmulationStation.
# Usa o Kodi próprio (build/build-kodi.sh) se ele estiver instalado e for da mesma versão do Kodi do Debian, de onde vêm
# a skin, os dados e os complementos binários. Sem ele, ou se ele não carregar, abre o do Debian.
# Duas arenas do malloc (o padrão chega a 8 por núcleo): com os complementos em Python (TMDb Helper, Jacktook) a memória do
# Kodi passava de 750 MB e ia quase toda para o swap; com 2 arenas, fica perto de 500 MB.
. /opt/btv9/gpu-env.sh
export MALLOC_ARENA_MAX=2
K=/opt/btv9/kodi
GUI="$HOME/.kodi/userdata/guisettings.xml"
cd "$HOME" || exit 1

# ajuste NOME VALOR: grava uma configuração (o Kodi está fechado; ele regrava o arquivo inteiro ao sair)
ajuste() {
  [ -f "$GUI" ] && ! grep -q "id=\"$1\">$2<" "$GUI" || return 0
  sed -i -e "/<setting id=\"$1\"/d" -e "s|</settings>|    <setting id=\"$1\">$2</setting>\n</settings>|" "$GUI"
}

if [ -x $K/kodi.bin ] && [ "$(dpkg-query -W -f='${Version}' kodi-bin 2>/dev/null)" = "$(cat $K/versao 2>/dev/null)" ]; then
  # vídeo pelo decodificador do aparelho, direto num plano da tela
  ajuste videoplayer.useprimedecoder true
  ajuste videoplayer.useprimerenderer 0
  while :; do
    LD_LIBRARY_PATH="$K:$LD_LIBRARY_PATH" MALLOC_MMAP_THRESHOLD_=131072 KODI_HOME=/usr/share/kodi \
      KODI_BIN_HOME=/usr/lib/aarch64-linux-gnu/kodi $K/kodi.bin --standalone --windowing=gbm
    rc=$?
    [ $rc = 65 ] || break   # 65: o Kodi pediu para reabrir
  done
  # 126/127: não carregou (biblioteca do sistema mudou)
  [ $rc = 126 ] || [ $rc = 127 ] || exit $rc
fi

# o Kodi do Debian não toca H.264 com essa opção ligada
ajuste videoplayer.useprimedecoder false
exec /usr/bin/kodi --standalone --windowing=gbm
