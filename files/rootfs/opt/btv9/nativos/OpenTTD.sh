#!/bin/sh
# OpenTTD: o controle vira mouse (padmouse.py) enquanto o jogo estiver aberto
/usr/bin/python3 /opt/btv9/padmouse.py & pm=$!
/usr/games/openttd
kill $pm 2>/dev/null
