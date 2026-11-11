#!/bin/sh
# Chamado pelo systemd quando o ES termina. So devolve o login no tty1 se o ES
# saiu sozinho (Quit no menu): se houver job do systemd (stop/restart/reboot), nao faz nada.
if systemctl list-jobs --no-legend 2>/dev/null | grep -q "emulationstation.service"; then exit 0; fi
systemctl --no-block start getty@tty1.service
