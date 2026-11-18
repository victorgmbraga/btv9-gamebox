#!/bin/sh
# Kodi (TV e mídia) direto na tela, sem ambiente gráfico (GBM + GLES2 na Mali-450).
# Sair pelo menu de energia do Kodi (ou segurar o botão Xbox 5 s) volta ao EmulationStation.
cd "$HOME" && exec /usr/bin/kodi --standalone --windowing=gbm
