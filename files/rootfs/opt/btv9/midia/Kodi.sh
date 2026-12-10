#!/bin/sh
# Kodi (TV e mídia) direto na tela, sem ambiente gráfico (GBM + GLES2 na Mali-450).
# Sair pelo menu de energia do Kodi (ou segurar o botão Xbox 5 s) volta ao EmulationStation.
# Duas arenas do malloc (o padrão chega a 8 por núcleo): com os complementos em Python (TMDb Helper, Jacktook) a memória do
# Kodi passava de 750 MB e ia quase toda para o swap; com 2 arenas, fica perto de 500 MB.
. /opt/btv9/gpu-env.sh
export MALLOC_ARENA_MAX=2
cd "$HOME" && exec /usr/bin/kodi --standalone --windowing=gbm
