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
  nmcli -t -f UUID,TYPE,ACTIVE connection show --order active 2>/dev/null | while IFS=: read -r uuid type active; do
    [ "$type" = 802-11-wireless ] || continue
    ssid=$(nmcli -e no -g 802-11-wireless.ssid connection show uuid "$uuid" 2>/dev/null | tr -d '\t\r\n')
    [ -n "$ssid" ] && printf '%s\t%s\t%s\n' "$uuid" "$([ "$active" = yes ] && echo 1 || echo 0)" "$ssid"
  done
}

uuids_for() { saved_list | SSID="$1" awk -F'\t' '$3 == ENVIRON["SSID"] { print $1 }'; }

active_profile() (
  set -o pipefail
  nmcli -t -f UUID,DEVICE connection show --active | awk -F: -v dev="$IF" '$2 == dev { print $1 }'
)

connect_new() (
  local candidate previous current u retries=-1
  local -a args=(device wifi connect "$ssid" ifname "$IF")

  if [ -n "$old" ]; then
    retries=$(nmcli -g connection.autoconnect-retries connection show uuid "${old%%$'\n'*}") || exit 1
  fi
  previous=$(active_profile) || exit 1
  read -r candidate < /proc/sys/kernel/random/uuid || exit 1
  candidate="btv9-wifi-$candidate"
  args+=(name "$candidate")
  [ -z "$pw" ] || args+=(password "$pw")

  rollback() {
    nmcli connection delete id "$candidate" >/dev/null 2>&1 || true
    if [ -n "$previous" ]; then
      current=$(active_profile 2>/dev/null) || return
      if [ "$current" != "$previous" ]; then
        nmcli -w 0 connection up uuid "$previous" ifname "$IF" >/dev/null 2>&1 || true
      fi
    fi
  }
  trap rollback EXIT
  trap 'exit 130' INT
  trap 'exit 143' TERM

  # O nome temporário força um perfil novo e deixa o nmcli detectar WPA2/WPA3.
  nmcli -w 40 "${args[@]}" || exit $?
  nmcli connection modify id "$candidate" connection.id "$ssid" \
    connection.autoconnect-retries "$retries" || exit $?
  trap - EXIT INT TERM

  # A senha nova já foi testada e o perfil novo está ativo.
  for u in $old; do
    nmcli connection delete uuid "$u" >/dev/null 2>&1 ||
      logger -t btv9-wifi "não foi possível apagar o perfil anterior $u"
  done
)

case "${1:-}" in
connect|forget)
  # Evita que duas alterações iniciadas pelo menu interfiram entre si.
  umask 077
  { exec 9>>/run/btv9-wifi.lock && flock -w 45 9; } || { echo FALHA; exit 1; }
  ;;
esac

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
    out=$(nmcli -w 40 connection up uuid "${old%%$'\n'*}" ifname "$IF" 2>&1); rc=$?
  else
    out=$(connect_new 2>&1); rc=$?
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
