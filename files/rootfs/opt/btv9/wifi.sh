#!/bin/bash
# BTV9: Wi-Fi para o menu do EmulationStation. Roda como root (sudo sem senha só para este script).
#   wifi.sh scan          -> ATIVA<TAB>SINAL<TAB>SEGURANÇA<TAB>SALVA<TAB>SSID   (uma rede por linha)
#   wifi.sh saved         -> ATIVA<TAB>UUID<TAB>SSID
#   wifi.sh connect SSID  -> senha (opcional) na entrada padrão; imprime OK, SENHA, NAOENCONTRADA ou FALHA
#   wifi.sh forget UUID
# A senha nunca vai na linha de comando do ES; aqui ela passa ao nmcli só durante a conexão.
set -u
export LC_ALL=C
IF=wlan0

# SSID de cada conexão Wi-Fi salva: UUID<TAB>ATIVA<TAB>SSID
saved_list() {
  nmcli -t -f UUID,TYPE,ACTIVE connection show 2>/dev/null | while IFS=: read -r uuid type active; do
    [ "$type" = 802-11-wireless ] || continue
    ssid=$(nmcli -e no -g 802-11-wireless.ssid connection show uuid "$uuid" 2>/dev/null | tr -d '\t\r\n')
    [ -n "$ssid" ] && printf '%s\t%s\t%s\n' "$uuid" "$([ "$active" = yes ] && echo 1 || echo 0)" "$ssid"
  done
}

uuids_for() { saved_list | awk -F'\t' -v s="$1" '$3 == s { print $1 }'; }

case "${1:-}" in
scan)
  saved=$(saved_list | cut -f3)
  nmcli -t -e yes -f IN-USE,SIGNAL,SECURITY,SSID device wifi list ifname "$IF" --rescan yes 2>/dev/null |
  while IFS= read -r line; do
    inuse=${line%%:*}; rest=${line#*:}
    sig=${rest%%:*};   rest=${rest#*:}
    sec=${rest%%:*};   ssid=${rest#*:}
    ssid=$(printf '%s' "$ssid" | sed 's/\\\(.\)/\1/g' | tr -d '\t\r\n')
    [ -n "$ssid" ] || continue
    s=0; printf '%s\n' "$saved" | grep -qxF -- "$ssid" && s=1
    printf '%s\t%s\t%s\t%s\t%s\n' "$([ "$inuse" = '*' ] && echo 1 || echo 0)" "$sig" "$sec" "$s" "$ssid"
  done | sort -t$'\t' -k1,1nr -k2,2nr | awk -F'\t' '!seen[$5]++'
  ;;
saved)
  saved_list | awk -F'\t' '{ print $2 "\t" $1 "\t" $3 }' | sort -t$'\t' -k1,1nr -k3,3
  ;;
connect)
  ssid=${2:?SSID}
  pw=; IFS= read -r pw || true
  old=$(uuids_for "$ssid")
  if [ -z "$pw" ] && [ -n "$old" ]; then
    # rede salva: usa a senha guardada
    out=$(nmcli -w 40 connection up uuid "$(echo "$old" | head -1)" ifname "$IF" 2>&1); rc=$?
  else
    # senha nova: apaga a conexão antiga desta rede e cria outra (o nmcli detecta WPA2/WPA3)
    for u in $old; do nmcli connection delete uuid "$u" >/dev/null 2>&1; done
    if [ -n "$pw" ]; then
      out=$(nmcli -w 40 device wifi connect "$ssid" password "$pw" ifname "$IF" 2>&1); rc=$?
    else
      out=$(nmcli -w 40 device wifi connect "$ssid" ifname "$IF" 2>&1); rc=$?
    fi
    # falhou: não deixa uma conexão com senha errada salva
    [ $rc -eq 0 ] || for u in $(uuids_for "$ssid"); do nmcli connection delete uuid "$u" >/dev/null 2>&1; done
  fi
  if [ $rc -eq 0 ]; then echo OK
  elif printf '%s' "$out" | grep -qiE 'secrets were required|psk|password|802-1x|key-mgmt'; then echo SENHA
  elif printf '%s' "$out" | grep -qi 'no network with ssid'; then echo NAOENCONTRADA
  else echo FALHA; fi
  logger -t btv9-wifi "connect '$ssid': rc=$rc $(printf '%s' "$out" | tail -1)"
  exit $rc
  ;;
forget)
  u=${2:?UUID}
  [[ $u =~ ^[0-9a-fA-F-]{36}$ ]] || { echo FALHA; exit 2; }
  nmcli connection delete uuid "$u" >/dev/null 2>&1 && echo OK || { echo FALHA; exit 1; }
  ;;
*)
  echo "uso: $0 scan | saved | connect SSID | forget UUID" >&2; exit 2;;
esac
