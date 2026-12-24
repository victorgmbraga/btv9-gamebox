#!/bin/bash
# BTV9: atualiza o EmulationStation a partir dos releases do GitHub (victorgmbraga/emulation-station-btv9, tags btv9-*).
#   es-update.sh check     mostra a versão instalada e a mais nova
#   es-update.sh download  baixa e confere a versão nova e deixa preparada (timer diário; não mexe no ES em uso)
#   es-update.sh apply     instala a versão preparada (roda antes de o ES iniciar: no boot ou ao reiniciar o ES)
#   es-update.sh confirm   (depois do início) após 60 s no ar, dá a versão nova como boa
#   es-update.sh rollback  volta para a versão anterior
#   es-update.sh menu      (menu do ES) procura tudo: baixa o ES novo, se houver, e atualiza a lista de pacotes. Responde:
#                            ES PRONTA|ATUAL|ERRO <tag>
#                            PACOTES <n>|ERRO          (pacotes do Debian/Armbian a atualizar)
#   es-update.sh system    (menu do ES) instala os pacotes (pelo serviço btv9-sys-update, fora do ES) e responde
#                            OK|FALHA e, se o sistema pedir, REINICIAR
#   es-update.sh apt-upgrade  (só pelo serviço btv9-sys-update) apt-get upgrade sem perguntas e sem remover nada
#   es-update.sh restart   (menu do ES) reinicia o ES para instalar a versão preparada
#   es-update.sh reboot    (menu do ES) reinicia o aparelho
# O kernel, o device tree e o u-boot NÃO são atualizados (pacotes *-ophub em hold; armbian-update não é usado).
# Se a versão nova cair 2 vezes nos primeiros 60 s, o apply seguinte volta sozinho para a anterior.
set -euo pipefail
REPO=victorgmbraga/emulation-station-btv9
ASSET=emulationstation-btv9-arm64.tar.gz
DIR=/opt/emulationstation
STAGE=/var/lib/btv9-es-update
log() { echo "$*"; logger -t btv9-es-update "$*"; }

TRIAL=$DIR/.update-trial
BAD=$DIR/.update-bad   # versão que caiu e voltou sozinha: não baixa de novo

restore_prev() {
  mv "$DIR/emulationstation.prev" "$DIR/emulationstation"
  if [ -d "$DIR/resources.prev" ]; then rm -rf "$DIR/resources"; mv "$DIR/resources.prev" "$DIR/resources"; fi
  [ -f "$DIR/VERSION.prev" ] && mv "$DIR/VERSION.prev" "$DIR/VERSION"
  rm -f "$TRIAL"
}

installed() { head -1 "$DIR/VERSION" 2>/dev/null || echo "local"; }

latest() {
  # tag do release mais novo cujo nome começa com btv9-
  curl -fsSL --max-time 30 "https://api.github.com/repos/$REPO/releases?per_page=10" | python3 -c '
import json, sys
for r in json.load(sys.stdin):
    if r["tag_name"].startswith("btv9-") and not r["draft"] and not r["prerelease"]:
        print(r["tag_name"]); break'
}

case "${1:-}" in
check)
  echo "instalada: $(installed)"
  echo "mais nova: $(latest || true)"
  if [ -f "$STAGE/ready" ]; then echo "preparada: $(cat "$STAGE/ready") (instala no próximo início do ES)"; fi
  ;;
download)
  # o timer e o menu do ES podem rodar ao mesmo tempo
  exec 9>/run/btv9-es-update.lock; flock -w 600 9
  tag=$(latest)
  [ -n "$tag" ] || { log "nenhum release encontrado"; exit 0; }
  if [ "$tag" = "$(installed)" ] || [ "$tag" = "$(cat "$STAGE/ready" 2>/dev/null)" ] || [ "$tag" = "$(cat "$BAD" 2>/dev/null)" ]; then
    echo "nada novo ($tag)"; exit 0
  fi
  rm -rf "$STAGE"; mkdir -p "$STAGE"; cd "$STAGE"
  url="https://github.com/$REPO/releases/download/$tag"
  curl -fsSL --max-time 300 -o "$ASSET" "$url/$ASSET"
  curl -fsSL --max-time 30 -o "$ASSET.sha256" "$url/$ASSET.sha256"
  sha256sum -c "$ASSET.sha256" >/dev/null || { log "$tag: checksum não confere, descartado"; rm -rf "$STAGE"; exit 1; }
  tar xzf "$ASSET"
  [ "$(head -1 emulationstation/VERSION)" = "$tag" ] || { log "$tag: pacote com versão diferente, descartado"; rm -rf "$STAGE"; exit 1; }
  if ldd emulationstation/emulationstation | grep -q 'not found'; then
    log "$tag: faltam bibliotecas no aparelho, descartado"; rm -rf "$STAGE"; exit 1
  fi
  rm -f "$ASSET" "$ASSET.sha256"
  echo "$tag" > ready
  log "$tag baixada; será instalada no próximo início do EmulationStation"
  ;;
apply)
  if [ -f "$TRIAL" ]; then
    # reinício logo depois de uma atualização: a versão nova caiu?
    n=$(( $(cat "$TRIAL") + 1 )); echo $n > "$TRIAL"
    if [ $n -ge 3 ] && [ -f "$DIR/emulationstation.prev" ]; then
      bad=$(installed); restore_prev; echo "$bad" > "$BAD"; log "$bad não ficou no ar; voltou para $(installed)"
    fi
    exit 0
  fi
  [ -f "$STAGE/ready" ] || exit 0
  tag=$(cat "$STAGE/ready")
  mkdir -p "$DIR/resources"
  if [ -f "$DIR/emulationstation" ]; then
    # guarda a versão atual para o rollback (na primeira instalação não há o que guardar)
    rm -rf "$DIR/resources.prev"
    cp -a "$DIR/emulationstation" "$DIR/emulationstation.prev"
    cp -a "$DIR/resources" "$DIR/resources.prev"
    [ -f "$DIR/VERSION" ] && cp -a "$DIR/VERSION" "$DIR/VERSION.prev" || echo local > "$DIR/VERSION.prev"
    echo 1 > "$TRIAL"
  fi
  install -m 755 "$STAGE/emulationstation/emulationstation" "$DIR/emulationstation.new"
  mv "$DIR/emulationstation.new" "$DIR/emulationstation"
  cp -a "$STAGE/emulationstation/resources/." "$DIR/resources/"
  cp "$STAGE/emulationstation/VERSION" "$DIR/VERSION"
  rm -rf "$STAGE"
  log "instalada $tag (anterior: $(head -1 "$DIR/VERSION.prev" 2>/dev/null || echo nenhuma))"
  ;;
confirm)
  [ -f "$TRIAL" ] || exit 0
  sleep 60
  systemctl is-active -q emulationstation && rm -f "$TRIAL" && log "$(installed) confirmada"
  ;;
rollback)
  [ -f "$DIR/emulationstation.prev" ] || { echo "sem versão anterior"; exit 1; }
  rm -rf "$STAGE"
  restore_prev
  log "voltou para $(installed)"
  systemctl restart emulationstation
  ;;
menu)
  if "$0" download >/dev/null 2>&1; then ok=1; else ok=0; fi
  if [ -f "$STAGE/ready" ]; then echo "ES PRONTA $(cat "$STAGE/ready")"
  elif [ $ok = 1 ]; then echo "ES ATUAL $(installed)"
  else echo "ES ERRO $(installed)"; fi
  if timeout 180 apt-get -qq -o DPkg::Lock::Timeout=60 update >/dev/null 2>&1; then
    echo "PACOTES $(apt-get -s upgrade --with-new-pkgs 2>/dev/null | grep -c '^Inst' || true)"
  else
    echo "PACOTES ERRO"
  fi
  ;;
system)
  # roda num serviço à parte: se o ES cair ou reiniciar no meio, o apt continua até o fim
  if systemctl start btv9-sys-update.service; then echo OK; else echo FALHA; fi
  [ -f /run/reboot-required ] && echo REINICIAR
  exit 0
  ;;
apt-upgrade)
  export DEBIAN_FRONTEND=noninteractive
  log "atualizando pacotes do sistema"
  apt-get -q -y -o DPkg::Lock::Timeout=600 -o Dpkg::Options::=--force-confdef -o Dpkg::Options::=--force-confold \
    upgrade --with-new-pkgs
  apt-get -q clean
  log "pacotes do sistema atualizados"
  ;;
restart)
  [ -f "$STAGE/ready" ] && systemctl --no-block restart emulationstation
  ;;
reboot)
  systemctl --no-block reboot
  ;;
*)
  echo "uso: $0 check | download | apply | confirm | rollback | menu | system | restart | reboot" >&2; exit 2;;
esac
