#!/bin/sh
# Chamado pelo systemd quando o menu (o serviço em $1; sem $1, o ES) termina. So devolve o login no tty1 se o menu
# saiu sozinho (Sair): se houver job do systemd (stop/restart/reboot), nao faz nada.
# Saida com erro (queda, ou "reiniciar" no menu do ES, que sai com 75): o Restart=on-failure sobe o menu de novo, e
# abrir o getty agora cancelaria isso (Conflicts=).
[ "${SERVICE_RESULT:-success}" = success ] || exit 0
if systemctl list-jobs --no-legend 2>/dev/null | grep -q "${1:-emulationstation.service}"; then exit 0; fi
systemctl --no-block start getty@tty1.service
