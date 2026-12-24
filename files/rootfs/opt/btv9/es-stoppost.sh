#!/bin/sh
# Chamado pelo systemd quando o ES termina. So devolve o login no tty1 se o ES
# saiu sozinho (Quit no menu): se houver job do systemd (stop/restart/reboot), nao faz nada.
# Saida com erro (queda, ou "reiniciar" no menu, que sai com 75): o Restart=on-failure sobe o ES de novo, e abrir o
# getty agora cancelaria isso (Conflicts=).
[ "${SERVICE_RESULT:-success}" = success ] || exit 0
if systemctl list-jobs --no-legend 2>/dev/null | grep -q "emulationstation.service"; then exit 0; fi
systemctl --no-block start getty@tty1.service
