#!/bin/bash
# BTV9: reativa a rede Wi-Fi salva quando o NetworkManager para de tentar sozinho (por exemplo, depois de uma
# falha na negociação WPA ele bloqueia a reconexão automática como se a senha estivesse errada).
# Só age com o wlan0 desconectado e a reconexão automática do aparelho ligada; espera entre tentativas cresce
# até 10 min. Não mexe no Wi-Fi enquanto o menu estiver usando o wifi.sh.
set -u
export LC_ALL=C
IF=wlan0
ESPERA=90       # segundos desconectado antes da primeira tentativa
ESPERA_MAX=600

estado() {      # 30 = disconnected (20 = sem rádio, 40..90 = conectando, 100 = conectado)
  local s
  s=$(nmcli -g GENERAL.STATE device show "$IF" 2>/dev/null) || return 1
  printf '%s' "${s%% *}"
}

perfil() {      # rede Wi-Fi salva com conexão automática, a usada mais recentemente
  nmcli -t -f UUID,TYPE,AUTOCONNECT,TIMESTAMP connection show 2>/dev/null |
    awk -F: '$2 == "802-11-wireless" && $3 == "yes" { print $4 "\t" $1 }' | sort -nr | head -1 | cut -f2
}

perdido=; desde=; espera=$ESPERA
while sleep 20; do
  # caminho rápido sem fork do nmcli nem D-Bus enquanto o Wi-Fi estiver conectado
  if [ "$(cat "/sys/class/net/$IF/operstate" 2>/dev/null)" = up ]; then
    perdido=; desde=; espera=$ESPERA
    continue
  fi
  if [ "$(estado)" != 30 ] ||
     [ "$(nmcli -g GENERAL.AUTOCONNECT device show "$IF" 2>/dev/null)" != yes ]; then
    perdido=; desde=; espera=$ESPERA
    continue
  fi
  [ -n "$desde" ] || { desde=$SECONDS; perdido=$SECONDS; }
  [ $((SECONDS - desde)) -ge "$espera" ] || continue

  uuid=$(perfil)
  if [ -n "$uuid" ]; then
    out=$( {
      flock -n 9 || { echo "menu do Wi-Fi em uso"; exit 75; }
      nmcli -w 40 connection up uuid "$uuid" ifname "$IF" 2>&1
    } 9>>/run/btv9-wifi.lock ); rc=$?
    logger -t btv9-wifi "watchdog: desconectado há $((SECONDS - perdido)) s; reativando $uuid: rc=$rc $(printf '%s' "$out" | tail -1)"
    [ $rc -eq 0 ] && { perdido=; desde=; espera=$ESPERA; continue; }
    [ $rc -eq 75 ] && continue   # menu ocupado: tenta de novo na próxima volta
  fi
  desde=$SECONDS
  espera=$((espera * 2)); [ $espera -le $ESPERA_MAX ] || espera=$ESPERA_MAX
done
