#!/bin/bash
# BTV9: atualização MANUAL do kernel, com o kernel atual preservado (docs/10-kernel.md). Rode como root, por SSH.
#   kernel-update.sh status            mostra o kernel em uso, o mais novo da série e se há um em teste
#   kernel-update.sh prepare [6.12.N]  baixa e confere o kernel (padrão: o mais novo da série); não muda o boot
#   kernel-update.sh install           instala ao lado do atual e aponta o uEnv.txt para ele; não reinicia
#   kernel-update.sh verify            confere vídeo, som, controle remoto, rede, cartão e menu
#   kernel-update.sh confirm           (no kernel novo) passa no verify e dá o kernel como bom
#   kernel-update.sh rollback          devolve o uEnv.txt anterior; vale no próximo boot
#   kernel-update.sh clean             apaga kernels instalados por aqui que não estão em uso nem são a volta
# Só troca kernel, módulos e initramfs. Device Tree, u-boot e pacotes do dpkg (em hold) não são tocados, e o
# armbian-update não é usado: ele sobrescreve /boot/zImage e /boot/uInitrd e apaga o kernel anterior.
set -euo pipefail

SERIE=6.12
REPO=https://github.com/ophub/kernel/releases
BOOT=${BTV9_BOOT:-/boot}          # BTV9_BOOT: pasta de teste, para exercitar o install sem tocar no boot real
MODS=/usr/lib/modules
DIR=/var/lib/btv9-kernel
STAGE=$DIR/stage
TESTE=$DIR/em-teste
UENV=$BOOT/uEnv.txt
ANTERIOR=$BOOT/uEnv.txt.btv9-anterior

log() { echo "$*"; logger -t btv9-kernel "$*" 2>/dev/null || true; }
erro() { log "ERRO: $*"; exit 1; }
[ "$(id -u)" = 0 ] || { echo "rode como root" >&2; exit 1; }

kernel_do_uenv() { sed -nE 's#^LINUX=/(vmlinuz-(.*)|zImage)$#\2#p' "$1"; }
pacote() { dpkg-query -W -f='${Version}' linux-image-ophub 2>/dev/null | sed -E 's/-1-ophub$/-ophub/'; }

# o boot real usa mesmo o uEnv.txt? (a imagem traz também um extlinux.conf com outras opções)
uenv_ativo() {
  local a t c
  a=$(sed -n 's/^APPEND=//p' /boot/uEnv.txt)
  c=" $(cat /proc/cmdline) "
  for t in $a; do
    case "$t" in root=*|video=*|drm.edid_firmware=*)
      case "$c" in *" $t "*) ;; *) return 1 ;; esac ;;
    esac
  done
  [ -n "$a" ]
}

mais_novo() {
  curl -fsSL --max-time 30 "$REPO/expanded_assets/kernel_stable" |
    grep -oE "${SERIE//./\\.}\.[0-9]+\.tar\.gz" | sed 's/\.tar\.gz$//' | sort -Vu | tail -1
}

cmd_status() {
  echo "em uso:      $(uname -r)"
  echo "pacote dpkg: $(pacote) (em hold)"
  echo "no boot:     $(grep -E '^LINUX=' "$UENV")"
  echo "mais novo:   $(mais_novo || echo 'sem resposta')"
  [ -f "$DIR/preparado" ] && echo "preparado:   $(cat "$DIR/preparado")"
  [ -f "$TESTE" ] && echo "em teste:    $(cat "$TESTE")"
  [ -f "$ANTERIOR" ] && echo "volta:       $(grep -E '^LINUX=' "$ANTERIOR")"
  return 0
}

cmd_prepare() {
  local v=${1:-} k t essenciais m falta=""
  [ -f "$TESTE" ] && erro "já há um kernel em teste ($(cat "$TESTE")): use confirm ou rollback"
  [ -n "$v" ] || v=$(mais_novo)
  [[ "$v" =~ ^${SERIE//./\\.}\.[0-9]+$ ]] || erro "versão '$v' fora da série $SERIE"
  k=$v-ophub
  [ "$k" != "$(uname -r)" ] || { echo "$k já está em uso"; return 0; }
  [ "$(df -Pm "$DIR" 2>/dev/null | awk 'NR==2{print $4}' || df -Pm / | awk 'NR==2{print $4}')" -ge 600 ] ||
    erro "menos de 600 MB livres no sistema"
  rm -rf "$STAGE" "$DIR/preparado"; mkdir -p "$STAGE"; cd "$STAGE"
  log "baixando $v"
  curl -fsSL --retry 3 --max-time 900 -o pacote.tar.gz "$REPO/download/kernel_stable/$v.tar.gz"
  tar xzf pacote.tar.gz --no-same-owner --strip-components=1 \
    "$v/boot-$k.tar.gz" "$v/modules-$k.tar.gz" "$v/sha256sums"
  rm -f pacote.tar.gz
  grep -E "  (boot|modules)-$k\.tar\.gz$" sha256sums > conferir
  [ "$(wc -l < conferir)" = 2 ] || erro "sha256sums sem os arquivos esperados"
  sha256sum -c conferir >/dev/null || erro "checksum não confere"
  mkdir boot modules
  tar xzf "boot-$k.tar.gz" --no-same-owner -C boot
  tar xzf "modules-$k.tar.gz" --no-same-owner -C modules
  rm -f "boot-$k.tar.gz" "modules-$k.tar.gz" conferir
  for t in "boot/vmlinuz-$k" "boot/config-$k" "boot/System.map-$k" "modules/$k/modules.builtin"; do
    [ -s "$t" ] || erro "pacote sem $t"
  done
  # todo módulo carregado hoje precisa existir no kernel novo
  essenciais=$(find "modules/$k" -name '*.ko*' -printf '%f\n' | sed -E 's/\.ko.*//' | tr '-' '_'
               sed -E 's#.*/##; s/\.ko$//' "modules/$k/modules.builtin" | tr '-' '_')
  for m in $(awk '{print $1}' /proc/modules); do
    grep -qxF "$m" <<<"$essenciais" || falta="$falta $m"
  done
  [ -z "$falta" ] || erro "módulos em uso que não existem em $k:$falta"
  echo "$k" > "$DIR/preparado"
  log "$k pronto para instalar (boot não foi alterado)"
}

cmd_install() {
  local k ini tmp lim
  [ -f "$TESTE" ] && erro "já há um kernel em teste ($(cat "$TESTE"))"
  [ -f "$DIR/preparado" ] || erro "nada preparado: rode prepare"
  k=$(cat "$DIR/preparado")
  [ -d "$STAGE/modules/$k" ] || erro "preparação incompleta: rode prepare de novo"
  uenv_ativo || erro "o boot atual não veio deste uEnv.txt; nada foi alterado"
  lim=$(df -Pm "$BOOT" | awk 'NR==2{print $4}')
  [ "$lim" -ge 150 ] || erro "menos de 150 MB livres em $BOOT (rode clean)"

  log "instalando $k ao lado de $(uname -r)"
  cp "$STAGE/boot/vmlinuz-$k" "$STAGE/boot/config-$k" "$STAGE/boot/System.map-$k" "$BOOT/"
  if [ ! -d "$MODS/$k" ]; then
    cp -a "$STAGE/modules/$k" "$MODS/.$k.novo"
    mv "$MODS/.$k.novo" "$MODS/$k"
  fi
  depmod -a "$k"
  # mkinitramfs direto: o update-initramfs chamaria o hook 99-uboot, que sobrescreve /boot/uInitrd
  ini=$(mktemp "$DIR/initrd.XXXXXX")
  mkinitramfs -o "$ini" "$k"
  if grep -q 'drm.edid_firmware=' "$UENV"; then
    # grep -c lê tudo: com pipefail, o grep -q mataria o lsinitramfs por SIGPIPE
    [ "$(lsinitramfs "$ini" | grep -c 'edid/btv9-tv.bin')" -gt 0 ] || { rm -f "$ini"; erro "initramfs sem a EDID da TV"; }
  fi
  cp "$ini" "$BOOT/initrd.img-$k"
  mkimage -A arm64 -O linux -T ramdisk -C none -n uInitrd -d "$ini" "$BOOT/uInitrd-$k" >/dev/null
  rm -f "$ini"
  [ "$(mkimage -l "$BOOT/uInitrd-$k" | grep -c 'AArch64 Linux RAMDisk')" -gt 0 ] || erro "uInitrd inválido"
  cmp -s "$STAGE/boot/vmlinuz-$k" "$BOOT/vmlinuz-$k" || erro "cópia do kernel não confere"
  sync

  cp "$UENV" "$ANTERIOR"
  tmp=$UENV.novo
  sed -E "s#^LINUX=.*#LINUX=/vmlinuz-$k#; s#^INITRD=.*#INITRD=/uInitrd-$k#" "$UENV" > "$tmp"
  # só LINUX e INITRD podem mudar
  [ "$(diff "$UENV" "$tmp" | grep -c '^>')" = 2 ] || { rm -f "$tmp"; erro "uEnv.txt inesperado; nada foi alterado"; }
  sync "$tmp" 2>/dev/null || sync
  mv "$tmp" "$UENV"
  sync
  echo "$k" > "$TESTE"
  log "$k instalado. Reinicie e rode: kernel-update.sh verify"
}

cmd_verify() {
  local f=0 e=/sys/class/drm/card0-HDMI-A-1 m
  ok() { echo "  ok     $1"; }
  ruim() { echo "  FALHA  $1"; f=$((f + 1)); }
  aviso() { echo "  aviso  $1"; }
  echo "kernel: $(uname -r)"
  if [ -f "$TESTE" ]; then
    [ "$(uname -r)" = "$(cat "$TESTE")" ] && ok "rodando o kernel em teste" || ruim "esperava $(cat "$TESTE")"
  fi
  [ "$(cat "$e/status" 2>/dev/null)" = connected ] && ok "HDMI conectado" || ruim "HDMI desconectado"
  grep -qx '1280x720' "$e/modes" 2>/dev/null && ok "modo 1280x720 disponível" || ruim "sem modo 1280x720"
  grep -qx '1920x1080' "$e/modes" 2>/dev/null && ok "modo 1920x1080 disponível" || ruim "sem modo 1920x1080"
  if grep -q 'drm.edid_firmware=' /proc/cmdline; then
    [ "$(wc -c < "$e/edid" 2>/dev/null || echo 0)" = 256 ] && ok "EDID da TV (256 bytes)" || ruim "EDID da TV não carregou"
  fi
  grep -qw lima /proc/modules && ls /dev/dri/renderD* >/dev/null 2>&1 && ok "GPU (lima)" || ruim "GPU (lima) ausente"
  grep -q '^ *[0-9]' /proc/asound/cards 2>/dev/null && ok "placa de som" || ruim "sem placa de som"
  grep -qi 'meson-ir' /proc/bus/input/devices && ok "receptor do controle remoto" || ruim "sem receptor do remoto"
  if grep -qiE 'xbox|x-box' /proc/bus/input/devices; then ok "controle Xbox"; else aviso "controle Xbox não conectado"; fi
  [ -n "$(ip route show default)" ] && ok "rede" || ruim "sem rota de rede"
  mountpoint -q /media/JOGOS && ok "cartão de jogos" || ruim "cartão de jogos não montado"
  systemctl -q is-active emulationstation btv9-launcher && ok "Menu (EmulationStation ou launcher)" || ruim "Menu parado"
  m=$(systemctl --failed --no-legend --plain | wc -l)
  [ "$m" = 0 ] && ok "nenhum serviço com falha" || aviso "$m serviço(s) com falha: $(systemctl --failed --no-legend --plain | awk '{print $1}' | tr '\n' ' ')"
  m=$(dmesg -l emerg,alert,crit,err 2>/dev/null | wc -l)
  [ "$m" = 0 ] || aviso "$m linha(s) de erro no dmesg (compare com o kernel anterior)"
  if [ "$f" = 0 ]; then echo "resultado: OK"; else echo "resultado: $f falha(s)"; return 1; fi
}

cmd_confirm() {
  [ -f "$TESTE" ] || erro "nenhum kernel em teste"
  [ "$(uname -r)" = "$(cat "$TESTE")" ] || erro "ainda não está rodando $(cat "$TESTE"): reinicie"
  cmd_verify || erro "verificação falhou; use rollback"
  rm -f "$TESTE" "$DIR/preparado"; rm -rf "$STAGE"
  log "$(uname -r) confirmado. Para voltar ao anterior: kernel-update.sh rollback"
}

cmd_rollback() {
  [ -f "$ANTERIOR" ] || erro "sem uEnv.txt anterior"
  cp "$ANTERIOR" "$UENV.novo"; sync; mv "$UENV.novo" "$UENV"; sync
  rm -f "$TESTE"
  log "boot voltou para: $(grep -E '^LINUX=' "$UENV"). Reinicie; depois, kernel-update.sh clean remove o outro"
}

cmd_clean() {
  local a b d k keep=" $(uname -r) $(pacote) " f
  [ -f "$TESTE" ] && keep="$keep$(cat "$TESTE") "
  a=$(kernel_do_uenv "$UENV"); [ -n "$a" ] && keep="$keep$a "
  if [ -f "$ANTERIOR" ]; then b=$(kernel_do_uenv "$ANTERIOR"); [ -n "$b" ] && keep="$keep$b "; fi
  for d in "$MODS"/*-ophub; do
    [ -d "$d" ] || continue
    k=${d##*/}
    case "$keep" in *" $k "*) continue ;; esac
    log "removendo $k"
    for f in vmlinuz config System.map initrd.img uInitrd; do rm -f "$BOOT/$f-$k"; done
    rm -rf "$d"
  done
  if [ ! -f "$TESTE" ]; then rm -rf "$STAGE" "$DIR/preparado"; fi
  sync
}

mkdir -p "$DIR"
case "${1:-}" in
  status) cmd_status ;;
  prepare) cmd_prepare "${2:-}" ;;
  install) cmd_install ;;
  verify) cmd_verify ;;
  confirm) cmd_confirm ;;
  rollback) cmd_rollback ;;
  clean) cmd_clean ;;
  *) echo "uso: $0 status | prepare [$SERIE.N] | install | verify | confirm | rollback | clean" >&2; exit 2 ;;
esac
