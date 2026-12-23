#!/bin/sh
# Crash Bandicoot: The Wrath of Cortex (NuWorld, port nativo com o renderizador OpenGL 2.1 da Mali-450; build/build-nuworld.sh).
# Dados importados da ISO do dono, opções e salvamentos no cartão, em nativos/nuworld.
. /opt/btv9/gpu-env.sh
D=/media/JOGOS/nativos/nuworld
# sem a linha "version = 2" o jogo trata o arquivo como antigo e troca a névoa de 100 por 40
[ -s "$D/settings.toml" ] || cp /opt/btv9/nuworld/settings.toml "$D/settings.toml"
exec /opt/btv9/nuworld/NuWorld --data-dir "$D" "$@"
