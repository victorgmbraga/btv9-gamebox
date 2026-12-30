#!/bin/bash
# BTV9 Game Box: instala o EmulationStation + RetroArch (e os ajustes do sistema) numa TV box BTV9/B9
# que já está rodando o Armbian (Debian 13) — ver docs/01-armbian.md.
#
# Rode NO APARELHO, como root, dentro da pasta do repositório:
#   sudo ./install.sh                  instala tudo
#   sudo ./install.sh --usuario joao   usa outra conta (padrão: a conta criada no 1º boot, UID 1000)
#   sudo ./install.sh --minimo         sem os jogos livres (ScummVM, OpenTTD, Doom...)
#   sudo ./install.sh --so-nativos     sem emuladores de console: só Jogos nativos, Doom e TV e mídia no menu
#   sudo ./install.sh --sem-boot       não mexe no /boot (splash e 720p)
#   sudo ./install.sh --sem-baixar     não baixa dados de jogos livres da internet (Quake, Cave Story)
#   sudo ./install.sh --reconfigurar   volta as configurações do usuário (ES, RetroArch, jogos) ao padrão
#   sudo ./install.sh --kodi-filmes    Kodi com filmes e séries no estilo do Stremio (docs/08-kodi.md)
#   sudo ./install.sh --sem-kodi       sem o Kodi (ex.: quando o Nuvio fica no lugar dele, docs/11-nuvio.md)
#   sudo ./install.sh --launcher       menu próprio, com os atalhos escritos à mão, no lugar do EmulationStation
#                                      (docs/12-launcher.md); depois de instalado, não precisa repetir a opção
# Pode rodar de novo quantas vezes quiser (ex.: depois de instalar o Super Mario 64 ou de trocar o cartão).
#
# O que NÃO é feito: Device Tree, u-boot e GPIO ficam como estão; os pacotes do kernel ficam em hold.
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FILES="$REPO_DIR/files"
CORES_URL=https://buildbot.libretro.com/nightly/linux/aarch64/latest
CARD=/media/JOGOS

USUARIO="" MINIMO=0 BOOT=1 BAIXAR=1 RECONF=0 KODI_FILMES=0 SO_NATIVOS=0 SEM_KODI=0 LAUNCHER=0
while [ $# -gt 0 ]; do
  case "$1" in
    --reconfigurar) RECONF=1; shift;;
    --usuario) USUARIO="$2"; shift 2;;
    --minimo) MINIMO=1; shift;;
    --so-nativos) SO_NATIVOS=1; shift;;
    --sem-boot) BOOT=0; shift;;
    --sem-baixar) BAIXAR=0; shift;;
    --kodi-filmes) KODI_FILMES=1; shift;;
    --sem-kodi) SEM_KODI=1; shift;;
    --launcher) LAUNCHER=1; shift;;
    -h|--help) sed -n '2,19p' "$0"; exit 0;;
    *) echo "opção desconhecida: $1" >&2; exit 2;;
  esac
done
[ $((SEM_KODI + KODI_FILMES)) -lt 2 ] || { echo "--sem-kodi e --kodi-filmes não combinam" >&2; exit 2; }

# sistemas emulados (pasta no cartão = nome no es_systems.cfg); --so-nativos deixa todos de fora
SISTEMAS_EMU=(nes snes gb gbc gba n64 mastersystem megadrive segacd pcengine pcenginecd psx atari2600 arcade mame)
# arquivos do repositório que não são copiados: com --so-nativos, os que só servem aos emuladores; com --sem-kodi, os do Kodi
PULAR=""
[ $SO_NATIVOS = 0 ] || PULAR='^opt/btv9/(n64\.sh|mame2003plus\.txt)$|^\.config/retroarch/config/(remaps/)?(Beetle|FinalBurn|Gambatte|Genesis|MAME|Nestopia|PCSX|Snes9x|Stella|mGBA)'
[ $SEM_KODI = 0 ] || PULAR="${PULAR:+$PULAR|}"'^opt/btv9/(midia/Kodi\.sh|kodi-texto\.py)$|^\.kodi/'
# quem já usa o launcher continua com ele
if systemctl is-enabled -q btv9-launcher.service 2>/dev/null; then LAUNCHER=1; fi

etapa() { printf '\n\033[1m== %s\033[0m\n' "$*"; }
aviso() { printf '\033[33mAVISO:\033[0m %s\n' "$*" >&2; }
falha() { printf '\033[31mERRO:\033[0m %s\n' "$*" >&2; exit 1; }

# ---------------------------------------------------------------- verificações
etapa "Verificando o aparelho"
[ "$(id -u)" = 0 ] || falha "rode como root: sudo ./install.sh"
[ "$(uname -m)" = aarch64 ] || falha "este instalador é para ARM64 (aarch64); este sistema é $(uname -m)"
. /etc/os-release
[ "${VERSION_CODENAME:-}" = trixie ] || falha "precisa do Debian 13 (trixie); este é ${PRETTY_NAME:-desconhecido}"
if ! tr -d '\0' < /proc/device-tree/compatible 2>/dev/null | grep -q 'amlogic,s905x'; then
  aviso "não parece um S905X (BTV9/B9). Continuando mesmo assim em 10 s (Ctrl+C cancela)."; sleep 10
fi
if [ -z "$USUARIO" ]; then
  USUARIO=$(getent passwd 1000 | cut -d: -f1 || true)
  [ -n "$USUARIO" ] || falha "nenhuma conta comum (UID 1000). Crie uma (adduser NOME) ou use --usuario NOME"
fi
getent passwd "$USUARIO" >/dev/null || falha "a conta '$USUARIO' não existe"
CASA=$(getent passwd "$USUARIO" | cut -d: -f6)
UID_U=$(id -u "$USUARIO"); GID_U=$(id -g "$USUARIO")
echo "Conta que vai rodar o menu e os jogos: $USUARIO ($CASA)"
echo "Memória: $(awk '/MemTotal/{printf "%d MB", $2/1024}' /proc/meminfo); livre em /: $(df -h / | awk 'NR==2{print $4}')"

# ---------------------------------------------------------------- pacotes
etapa "Instalando pacotes do Debian"
PACOTES=(
  # base do EmulationStation (o binário vem do GitHub; estas são as bibliotecas dele)
  libsdl2-2.0-0 libfreeimage3 libfreetype6 libcurl4t64 curl ca-certificates python3 unzip sudo
  alsa-utils network-manager plymouth plymouth-themes locales
  # RetroArch (também abre Cave Story e Quake, que são jogos nativos)
  retroarch retroarch-assets libretro-core-info
  # bibliotecas do Lighthouse (Banjo-Kazooie), se você compilar ele
  libtinyxml2-11 libspdlog1.15 libfmt10 libsdl2-net-2.0-0 libzip5 libopengl0
  # bibliotecas do re3 e do reVC, se você compilar eles
  libopenal1 libmpg123-0t64
  libpng16-16t64 libgles2
  # CatTube (YouTube para TV), se você compilar ele: player, compositor mínimo, JS leve (qjs no lugar do Deno) e
  # a criptografia opcional do yt-dlp
  mpv cage seatd wlr-randr quickjs python3-pycryptodome
  # biblioteca do Nuvio, se você compilar ele (as outras vêm com o mpv)
  libsdl2-image-2.0-0
  # biblioteca do Diablo (DevilutionX), se você instalar ele
  libsodium23
  # para compilar btv9-opaque.so, btv9-hold-exit e nec-remote (arquivos C, alguns segundos)
  gcc libc6-dev
)
[ $SO_NATIVOS = 1 ] || PACOTES+=(
  # núcleos do RetroArch que o Debian já tem
  libretro-nestopia libretro-snes9x libretro-gambatte libretro-mgba libretro-genesisplusgx
  # bibliotecas do mupen64plus (Nintendo 64), se você compilar ele
  libminizip1t64 libspeexdsp1
)
[ $SEM_KODI = 1 ] || PACOTES+=(
  # TV e mídia: Kodi direto na tela (YouTube, Netflix, Prime pelos complementos — docs/08-kodi.md)
  kodi kodi-inputstream-adaptive kodi-peripheral-joystick
)
[ $MINIMO = 1 ] || PACOTES+=(
  dsda-doom freedoom
  scummvm beneath-a-steel-sky flight-of-the-amazon-queen drascula lure-of-the-temptress
  openttd openttd-opengfx openttd-openmsx openttd-opensfx
)
export DEBIAN_FRONTEND=noninteractive
apt-get update -q
# Snes9x e Genesis Plus GX estão em non-free no Debian (o Armbian já vem com contrib e non-free ligados)
[ $SO_NATIVOS = 1 ] || apt-cache show libretro-snes9x >/dev/null 2>&1 || \
  falha "o apt não acha libretro-snes9x: ative 'contrib non-free' em /etc/apt/sources.list.d/debian.sources (Components:) e rode de novo"
apt-get install -y -q --no-install-recommends "${PACOTES[@]}"

# kernel, device tree e u-boot do ophub não mudam com o apt (não modificar Device Tree)
for p in $(dpkg-query -W -f='${Package}\n' '*-ophub' 2>/dev/null); do apt-mark hold "$p" >/dev/null; done
echo "pacotes do kernel em hold: $(apt-mark showhold | tr '\n' ' ')"

# pt_BR para os programas que leem o idioma do sistema
if ! locale -a 2>/dev/null | grep -qi '^pt_BR.utf8$'; then
  sed -i 's/^# *pt_BR.UTF-8 UTF-8/pt_BR.UTF-8 UTF-8/' /etc/locale.gen && locale-gen >/dev/null
fi

# ---------------------------------------------------------------- conta do usuário
etapa "Ajustando a conta $USUARIO"
for g in audio video input render tty games plugdev netdev; do
  getent group "$g" >/dev/null && usermod -aG "$g" "$USUARIO"
done
# não precisa (e é mais seguro sem): disco cru, docker, porta serial
for g in disk docker dialout; do id -nG "$USUARIO" | grep -qw "$g" && gpasswd -d "$USUARIO" "$g" >/dev/null || true; done

# ---------------------------------------------------------------- arquivos
# copia uma árvore trocando @USER@/@HOME@; guarda o original como .antes-btv9 (só na primeira vez)
#   copiar_arvore ORIGEM DESTINO DONO [manter]   — com "manter", arquivos que já existem ficam como estão
copiar_arvore() {
  local src="$1" dst="$2" dono="$3" manter="${4:-}"
  ( cd "$src" && find . -type f ) | while IFS= read -r rel; do
    if [ -n "$PULAR" ] && [[ "${rel#./}" =~ $PULAR ]]; then continue; fi
    local s="$src/${rel#./}" d="$dst/${rel#./}"
    if [ "$manter" = manter ] && [ -e "$d" ]; then continue; fi
    mkdir -p "$(dirname "$d")"
    local tmp; tmp=$(mktemp)
    if grep -Iq . "$s" 2>/dev/null; then
      sed -e "s#@HOME@#$CASA#g" -e "s#@USER@#$USUARIO#g" "$s" > "$tmp"
    else
      cp "$s" "$tmp"
    fi
    if [ -f "$d" ] && ! cmp -s "$tmp" "$d" && [ ! -e "$d.antes-btv9" ]; then cp -a "$d" "$d.antes-btv9"; fi
    install -m "$(stat -c %a "$s")" -o "$dono" -g "$dono" "$tmp" "$d"
    rm -f "$tmp"
  done
}

etapa "Copiando scripts e configurações do sistema"
copiar_arvore "$FILES/rootfs" / root
# scripts executáveis mesmo se o repositório veio sem o bit de execução (ex.: baixado como zip)
chmod 755 /opt/btv9/*.sh /opt/btv9/*.py /opt/btv9/nativos/*.sh /opt/btv9/midia/*.sh
chmod 0440 /etc/sudoers.d/btv9-*
visudo -cq || falha "sudoers inválido (veja /etc/sudoers.d/btv9-*)"

etapa "Copiando as configurações do menu e do RetroArch"
# na pasta do usuário só cria o que falta (controles configurados e opções dos jogos ficam);
# --reconfigurar troca tudo pelo padrão do repositório (o anterior fica como .antes-btv9)
if [ $RECONF = 1 ]; then copiar_arvore "$FILES/home" "$CASA" "$USUARIO"
else copiar_arvore "$FILES/home" "$CASA" "$USUARIO" manter; fi
if [ $SO_NATIVOS = 1 ]; then
  # tira do menu os sistemas emulados; o resto do arquivo (inclusive sistemas seus) fica como está
  python3 -I - "$CASA/.emulationstation/es_systems.cfg" "${SISTEMAS_EMU[@]}" <<'PY'
import re, shutil, sys
arq, emu = sys.argv[1], set(sys.argv[2:])
antes = open(arq, encoding="utf-8").read()
def filtra(m):
    nome = re.search(r"<name>\s*(.*?)\s*</name>", m[0])
    return "" if nome and nome[1] in emu else m[0]
depois = re.sub(r"[ \t]*<system>.*?</system>[ \t]*\n?", filtra, antes, flags=re.S)
if depois != antes:
    shutil.copy2(arq, arq + ".antes-so-nativos")
    open(arq, "w", encoding="utf-8").write(depois)
    print("sistemas emulados tirados do menu (o anterior ficou em es_systems.cfg.antes-so-nativos)")
PY
fi
mkdir -p "$CASA/roms/saves" "$CASA/roms/states" "$CASA/.emulationstation/themes"
rm -rf "$CASA/.emulationstation/themes/minui"
cp -r "$REPO_DIR/theme/minui" "$CASA/.emulationstation/themes/minui"
chown -R "$USUARIO:$USUARIO" "$CASA/roms" "$CASA/.emulationstation" "$CASA/.config" "$CASA/.local"
[ ! -d "$CASA/.kodi" ] || chown -R "$USUARIO:$USUARIO" "$CASA/.kodi"

# ---------------------------------------------------------------- utilitários e daemons em C
etapa "Compilando btv9-opaque.so, btv9-hold-exit e nec-remote"
gcc -O2 -mcpu=cortex-a53 -shared -fPIC -o /opt/btv9/btv9-opaque.so "$REPO_DIR/build/opaque/btv9-opaque.c" -ldl
chmod 644 /opt/btv9/btv9-opaque.so
gcc -O2 -mcpu=cortex-a53 -o /opt/btv9/btv9-hold-exit "$REPO_DIR/build/daemons/btv9-hold-exit.c"
chmod 755 /opt/btv9/btv9-hold-exit
rm -f /opt/btv9/xbox-hold-exit.py
tmp_nec=$(mktemp -d)
awk '/^#define[[:space:]]+KEY_[A-Z0-9_]+[[:space:]]+([0-9]+|0x[0-9a-fA-F]+)/ { printf "{\"%s\", %s},\n", $2, $3 }' \
  /usr/include/linux/input-event-codes.h > "$tmp_nec/nec-keycodes.inc"
gcc -O2 -mcpu=cortex-a53 -I"$tmp_nec" -o /usr/local/sbin/nec-remote "$REPO_DIR/build/daemons/nec-remote.c"
chmod 755 /usr/local/sbin/nec-remote
rm -rf "$tmp_nec"

# ---------------------------------------------------------------- núcleos libretro
etapa "Baixando núcleos do RetroArch que o Debian não tem (buildbot do libretro)"
LR=/usr/local/lib/libretro; mkdir -p "$LR"
NUCLEOS=(nxengine tyrquake)   # Cave Story e Quake
[ $SO_NATIVOS = 1 ] || NUCLEOS+=(pcsx_rearmed fbneo mame2003 mame2003_plus stella mednafen_pce_fast genesis_plus_gx)
for c in "${NUCLEOS[@]}"; do
  if [ -f "$LR/${c}_libretro.so" ]; then echo "$c: já instalado ($(cat "$LR/$c.commit" 2>/dev/null || echo ?))"; continue; fi
  tmp=$(mktemp -d)
  if curl -fsSL --retry 2 --max-time 300 -o "$tmp/c.zip" "$CORES_URL/${c}_libretro.so.zip" && unzip -q "$tmp/c.zip" -d "$tmp"; then
    install -m 644 "$tmp/${c}_libretro.so" "$LR/${c}_libretro.so"
    echo "buildbot-$(date +%F)" > "$LR/$c.commit"; echo "$c: ok"
  else
    aviso "$c: não foi possível baixar (o sistema dele fica sem funcionar até instalar o núcleo)"
  fi
  rm -rf "$tmp"
done
# o RetroArch só associa as informações do núcleo (ex.: salvamento) se ele estiver na pasta de núcleos dele
CORES="$CASA/.config/retroarch/cores"; mkdir -p "$CORES"
for d in /usr/lib/aarch64-linux-gnu/libretro "$LR"; do   # os de /usr/local vêm por último e ganham
  for so in "$d"/*_libretro.so; do [ -e "$so" ] && ln -sfn "$so" "$CORES/$(basename "$so")"; done
done
chown -hR "$USUARIO:$USUARIO" "$CORES"

# ---------------------------------------------------------------- EmulationStation
etapa "Instalando o EmulationStation (release mais recente do GitHub)"
if [ -x /opt/emulationstation/emulationstation ]; then
  echo "já instalado: $(head -1 /opt/emulationstation/VERSION 2>/dev/null || echo local) — atualizações chegam pelo menu do ES"
else
  /opt/btv9/es-update.sh download
  /opt/btv9/es-update.sh apply
  [ -x /opt/emulationstation/emulationstation ] || falha "não foi possível instalar o EmulationStation"
  echo "instalado: $(head -1 /opt/emulationstation/VERSION)"
fi

# ---------------------------------------------------------------- launcher (no lugar do ES, que fica de reserva)
if [ $LAUNCHER = 1 ]; then
  etapa "Instalando o launcher (release mais recente do GitHub)"
  if [ -x /opt/btv9/launcher/btv9-launcher ]; then
    echo "já instalado: $(head -1 /opt/btv9/launcher/VERSION 2>/dev/null || echo local) — atualizações chegam pelo menu dele"
  else
    MENU=launcher /opt/btv9/es-update.sh download || true
    MENU=launcher /opt/btv9/es-update.sh apply
    if [ -x /opt/btv9/launcher/btv9-launcher ]; then echo "instalado: $(head -1 /opt/btv9/launcher/VERSION)"
    else
      aviso "não foi possível baixar o launcher: o menu fica sendo o EmulationStation. Compile no PC com build/build-launcher.sh --deploy (docs/12-launcher.md) e rode de novo com --launcher"
      LAUNCHER=0
    fi
  fi
fi

# ---------------------------------------------------------------- Kodi
etapa "Kodi: idioma português do Brasil"
# o Debian só traz o inglês; o pacote de idioma vem do repositório oficial do Kodi (versão Omega = Kodi 21)
LANG_PT="$CASA/.kodi/addons/resource.language.pt_br"
if [ $SEM_KODI = 1 ]; then echo "pulado (--sem-kodi)"
elif [ -f "$LANG_PT/addon.xml" ]; then echo "já instalado"
elif [ $BAIXAR = 1 ]; then
  tmp=$(mktemp -d); url=https://mirrors.kodi.tv/addons/omega/resource.language.pt_br
  zip=$(curl -fsSL --max-time 60 "$url/" | grep -oE 'resource\.language\.pt_br-[0-9.]+\.zip' | sort -uV | tail -1 || true)
  if [ -n "$zip" ] && curl -fsSL --max-time 120 -o "$tmp/l.zip" "$url/$zip" && unzip -q "$tmp/l.zip" -d "$tmp"; then
    mkdir -p "$CASA/.kodi/addons" && rm -rf "$LANG_PT" && mv "$tmp/resource.language.pt_br" "$LANG_PT"
    chown -R "$USUARIO:$USUARIO" "$CASA/.kodi"; echo "instalado: $zip"
  else
    aviso "não foi possível baixar o idioma do Kodi (ele abre em inglês; escolha o idioma no menu dele)"
  fi
  rm -rf "$tmp"
fi

if [ $KODI_FILMES = 1 ]; then
  etapa "Kodi: filmes e séries (Arctic Fuse 2, TMDb Helper e Jacktook)"
  if [ $BAIXAR = 0 ]; then
    aviso "--sem-baixar: os complementos de filmes e séries do Kodi não foram instalados"
  else
    # o Kodi do Debian não traz o repositório oficial (dependências e atualizações dos complementos)
    apt-get install -y -q --no-install-recommends kodi-repository-kodi
    # o script fecha o Kodi antes de tudo (ele grava as configurações ao sair); as daqui vêm depois
    rc=0; python3 -I "$FILES/scripts/kodi-filmes.py" "$CASA" || rc=$?
    if [ $RECONF = 1 ]; then copiar_arvore "$FILES/kodi-filmes" "$CASA" "$USUARIO"
    else copiar_arvore "$FILES/kodi-filmes" "$CASA" "$USUARIO" manter; fi
    chown -R "$USUARIO:$USUARIO" "$CASA/.kodi"
    case $rc in
      0) ;;
      3) aviso "abra o Kodi uma vez (TV e mídia → Kodi), saia dele e rode de novo: sudo ./install.sh --kodi-filmes";;
      *) aviso "os complementos de filmes e séries do Kodi não foram instalados (veja o erro acima)";;
    esac
  fi
fi

# ---------------------------------------------------------------- cartão de jogos
etapa "Cartão de jogos (rótulo JOGOS, exFAT)"
mkdir -p "$CARD"
if ! grep -q "[[:space:]]$CARD[[:space:]]" /etc/fstab; then
  cp -a /etc/fstab /etc/fstab.antes-btv9
  echo "LABEL=JOGOS  $CARD  exfat  defaults,noatime,nofail,x-systemd.device-timeout=10s,uid=$UID_U,gid=$GID_U,fmask=0022,dmask=0022,X-fstrim.notrim  0  0" >> /etc/fstab
  systemctl daemon-reload
fi
# o fstrim semanal estoura o tempo no cartão (erase error -110 no S905X): só a eMMC é limpa
if grep -q "[[:space:]]$CARD[[:space:]]" /etc/fstab && ! grep "[[:space:]]$CARD[[:space:]]" /etc/fstab | grep -q X-fstrim.notrim; then
  cp -a /etc/fstab /etc/fstab.antes-notrim
  sed -i "\#[[:space:]]$CARD[[:space:]]#s#\(exfat[[:space:]]\+\)\([^[:space:]]\+\)#\1\2,X-fstrim.notrim#" /etc/fstab
  systemctl daemon-reload
fi
mount "$CARD" 2>/dev/null || true
if mountpoint -q "$CARD"; then
  echo "cartão montado: $(df -h "$CARD" | awk 'NR==2{print $2" total, "$4" livres"}')"
  mkdir -p "$CARD/doom" "$CARD/bios" "$CARD/nativos"
  if [ $SO_NATIVOS = 0 ]; then
    for s in "${SISTEMAS_EMU[@]}"; do mkdir -p "$CARD/$s"; done
    # o LEIA-ME explica as pastas dos emuladores
    [ -f "$CARD/LEIA-ME.txt" ] || cp "$FILES/cartao/LEIA-ME.txt" "$CARD/LEIA-ME.txt"
  fi
  # Freedoom (pacote do Debian, licença BSD)
  for w in /usr/share/games/doom/freedoom1.wad /usr/share/games/doom/freedoom2.wad; do
    [ -f "$w" ] && [ ! -f "$CARD/doom/$(basename "$w")" ] && cp "$w" "$CARD/doom/"
  done
else
  aviso "nenhum cartão com o rótulo JOGOS. Formate um cartão em exFAT com esse nome (docs/03-cartao-de-jogos.md) e rode o instalador de novo."
fi

# ---------------------------------------------------------------- jogos livres com dados baixados
baixar() { curl -fsSL --retry 2 --max-time 600 -o "$2" "$1"; }
if [ $BAIXAR = 1 ] && [ $MINIMO = 0 ] && mountpoint -q "$CARD"; then
  etapa "Dados de jogos livres (no cartão, pasta nativos/)"
  tmp=$(mktemp -d)
  if [ ! -f "$CARD/nativos/quake/id1/pak0.pak" ]; then
    echo "LibreQuake 0.09 (BSD)..."
    if baixar https://github.com/lavenderdotpet/LibreQuake/releases/download/v0.09-beta/full.zip "$tmp/lq.zip"; then
      unzip -q "$tmp/lq.zip" 'full/id1/*' -d "$tmp" && rm -rf "$tmp/full/id1/docs/branding"
      mkdir -p "$CARD/nativos/quake" && cp -r "$tmp/full/id1" "$CARD/nativos/quake/"
      python3 -I "$FILES/scripts/quake-colormap.py" "$CARD/nativos/quake/id1"
    else aviso "LibreQuake: download falhou"; fi
  fi
  if [ ! -f "$CARD/nativos/cavestory/Doukutsu.exe" ]; then
    echo "Cave Story (freeware)..."
    if baixar https://github.com/libretro/nxengine-libretro/archive/refs/heads/master.tar.gz "$tmp/nx.tgz"; then
      mkdir -p "$tmp/nx" && tar xzf "$tmp/nx.tgz" -C "$tmp/nx" --strip-components=1
      mkdir -p "$CARD/nativos/cavestory" && cp -r "$tmp/nx/datafiles/." "$CARD/nativos/cavestory/"
    else aviso "Cave Story: download falhou"; fi
  fi
  rm -rf "$tmp"
fi

# ---------------------------------------------------------------- jogos nativos: só aparecem se estiverem instalados
etapa "Jogos nativos disponíveis"
nativo_ok() {
  case "$1" in
    "Banjo-Kazooie.sh") [ -x /opt/btv9/lighthouse/Lighthouse ];;
    "Super Mario 64.sh") [ -x /opt/btv9/sm64/sm64 ];;
    "Beneath a Steel Sky.sh") [ -d /usr/share/scummvm/beneath-a-steel-sky ];;
    "Flight of the Amazon Queen.sh") [ -d /usr/share/scummvm/flight-of-the-amazon-queen ];;
    "Drascula.sh") [ -d /usr/share/scummvm/drascula ];;
    "Lure of the Temptress.sh") [ -d /usr/share/scummvm/lure-of-the-temptress ];;
    "OpenTTD.sh") [ -x /usr/games/openttd ];;
    "Cave Story.sh") [ -f "$CARD/nativos/cavestory/Doukutsu.exe" ];;
    "Quake (LibreQuake).sh") [ -f "$CARD/nativos/quake/id1/pak0.pak" ];;
    "GTA 2.sh") [ -x /opt/btv9/gta2/gta2.aarch64 ] && [ -d "$CARD/nativos/gta2/data" ];;
    "Crash - The Wrath of Cortex.sh") [ -x /opt/btv9/nuworld/NuWorld ] && [ -d "$CARD/nativos/nuworld/disc" ];;
    "Mario Party Trinity.sh") [ -x /opt/btv9/mptrinity/mptrinity ] && [ -d "$CARD/nativos/marioparty" ];;
    "Need for Speed Underground 2.sh") [ -x /opt/btv9/nfsu2/nfsu2-vita ] && [ -d "$CARD/nativos/nfsu2/data/nfsu2" ];;
    "OpenLara.sh") [ -x /opt/btv9/openlara/OpenLara ] && [ -d "$CARD/nativos/openlara" ];;
    "Diablo.sh") [ -x /opt/btv9/devilutionx/devilutionx ] && [ -n "$(find "$CARD/nativos/diablo" -maxdepth 1 -iname '*.mpq' 2>/dev/null)" ];;
    "Perfect Dark.sh") [ -x /opt/btv9/perfectdark/pd.arm64 ] && [ -f "$CARD/nativos/perfectdark/pd.ntsc-final.z64" ];;
    "Super Mario World.sh") [ -x /opt/btv9/smw/smw ] && [ -f /opt/btv9/smw/smw_assets.dat ];;
    "Super Metroid.sh") [ -x /opt/btv9/sm/sm ] && [ -f "$CARD/nativos/sm/sm.smc" ];;
    "WipEout.sh") [ -x /opt/btv9/wipeout/wipegame ] && [ -d "$CARD/nativos/wipeout/wipeout/common" ];;
    "Zelda - A Link to the Past.sh") [ -x /opt/btv9/zelda3/zelda3 ] && [ -f /opt/btv9/zelda3/zelda3_assets.dat ];;
    "re3.sh") [ -x /opt/btv9/re3/re3 ] && [ -d "$CARD/nativos/re3/models" ];;
    "reVC.sh") [ -x /opt/btv9/revc/reVC ] && [ -d "$CARD/nativos/revc/models" ];;
    *) true;;
  esac
}
for f in "$FILES/rootfs/opt/btv9/nativos/"*.sh; do
  n=$(basename "$f")
  if nativo_ok "$n"; then echo "  sim  ${n%.sh}"; else rm -f "/opt/btv9/nativos/$n"; echo "  não  ${n%.sh}"; fi
done
echo "(Super Mario 64, Banjo-Kazooie e outros precisam da SUA cópia do jogo: docs/05-jogos-nativos.md)"

# ---------------------------------------------------------------- serviços e ajustes de desempenho
etapa "Serviços, memória e Wi-Fi"
sysctl --system >/dev/null 2>&1 || true
systemd-tmpfiles --create /etc/tmpfiles.d/btv9-zswap.conf >/dev/null 2>&1 || true
# zram com lz4 (3-5x mais rápido na Cortex-A53 que zstd; vale no próximo boot)
if [ -f /etc/default/armbian-zram-config ]; then
  [ -e /etc/default/armbian-zram-config.antes-btv9 ] || cp -a /etc/default/armbian-zram-config /etc/default/armbian-zram-config.antes-btv9
  sed -i -E 's/^#?(SWAP_ALGORITHM|ZRAM_COMP_ALGORITHM|ALGO)=.*/\1=lz4/' /etc/default/armbian-zram-config
fi
nmcli general reload conf >/dev/null 2>&1 || true
systemctl daemon-reload
udevadm control --reload-rules && udevadm trigger --subsystem-match=misc --sysname-match=uinput || true
systemctl restart systemd-journald systemd-resolved 2>/dev/null || true
# o que não é usado nesta caixa (Bluetooth não funciona; logs são voláteis; timers/serviços ociosos do Armbian)
for s in bluetooth.service rpcbind.service rpcbind.socket; do systemctl mask --now "$s" >/dev/null 2>&1 || true; done
for s in nfs-blkmap.service vnstat.service rsyslog.service openvpn.service nfs-client.target remote-fs.target \
         rng-tools-debian.service cron.service e2scrub_reap.service e2scrub_all.timer logrotate.timer \
         dpkg-db-backup.timer NetworkManager-wait-online.service btv9-cattube-watchdog.service; do
  systemctl disable --now "$s" >/dev/null 2>&1 || true
done
rm -f /etc/systemd/system/btv9-cattube-watchdog.service
systemctl enable btv9-hold-exit.service btv9-wifi-watchdog.service btv9-es-update.timer
if [ $LAUNCHER = 1 ]; then systemctl disable emulationstation.service; systemctl enable btv9-launcher.service
else systemctl disable btv9-launcher.service; systemctl enable emulationstation.service; fi
systemctl enable --now seatd.service >/dev/null 2>&1 || true
# YouTube (CatTube) só aparece no menu depois de compilado (build/build-cattube.sh --deploy). Sobras de versões
# anteriores: o nome antigo no menu e o script que forçava o decodificador (o Loveseat já lê o mpv.conf).
rm -f /opt/btv9/midia/CatTube.sh /opt/btv9/cattube-mpv/scripts/btv9-hwdec.lua
[ -x /opt/btv9/cattube/cattube ] || rm -f /opt/btv9/midia/YouTube.sh
# o mesmo para o Nuvio (build/build-nuvio.sh --deploy). Quem tirou o Kodi do menu para usar o Nuvio (docs/11-nuvio.md)
# continua sem ele.
[ -x /opt/btv9/nuvio/nuvio ] || rm -f /opt/btv9/midia/Nuvio.sh
if [ $SEM_KODI = 1 ]; then   # um Kodi já instalado só sai do menu
  [ ! -e /opt/btv9/midia/Kodi.sh ] || mv -f /opt/btv9/midia/Kodi.sh /opt/btv9/midia/Kodi.sh.antes-sem-kodi
elif [ -e /opt/btv9/midia/Kodi.sh.antes-nuvio.bak ]; then
  mv -f /opt/btv9/midia/Kodi.sh /opt/btv9/midia/Kodi.sh.antes-nuvio.bak
fi
# atalhos do launcher: depois de criada, a lista é de quem usa (nem o --reconfigurar mexe nela). O que não está instalado
# começa comentado; num comando com parâmetros, o jogo é o último deles.
ATALHOS="$CASA/.config/btv9-launcher/atalhos.conf"
if [ $LAUNCHER = 1 ] && [ ! -e "$ATALHOS" ]; then
  install -d -o "$USUARIO" -g "$USUARIO" "$(dirname "$ATALHOS")"
  while IFS= read -r l; do
    if [[ "$l" =~ ^[^#[].*\ \|\ (/.*)$ ]]; then
      c=${BASH_REMATCH[1]}; [ -e "$c" ] || [ -e "${c##* }" ] || l="# $l"
    fi
    printf '%s\n' "$l"
  done < "$FILES/launcher/atalhos.conf" > "$ATALHOS"
  chown "$USUARIO:$USUARIO" "$ATALHOS"
fi
systemctl restart btv9-hold-exit.service btv9-wifi-watchdog.service
# o brcmfmac carrega pelo initramfs; roamoff=1 (modprobe.d/btv9-brcmfmac.conf) vale a partir do próximo boot
if [ "$(cat /sys/module/brcmfmac/parameters/roamoff 2>/dev/null)" = 0 ]; then
  update-initramfs -u >/dev/null || aviso "update-initramfs falhou: roamoff do Wi-Fi não vale no próximo boot"
fi
# controle 2.4 GHz original (docs/09-controle-remoto.md); a unidade só roda se houver /dev/lirc0.
# O Power só desliga segurado 5 s (logind lê o drop-in no próximo boot ou com o reload abaixo).
systemctl enable nec-remote.service
systemctl restart nec-remote.service || true
systemctl reload systemd-logind 2>/dev/null || true

# ---------------------------------------------------------------- boot: splash, 720p e zswap off
if [ $BOOT = 1 ]; then
  etapa "Boot: imagem de abertura, 720p no console e zswap desligado (evita compressão dupla com zram)"
  if [ -f /boot/uEnv.txt ]; then
    B=/root/btv9-backup-boot; mkdir -p "$B"
    [ -f "$B/uEnv.txt" ] || cp -a /boot/uEnv.txt "$B/uEnv.txt"
    [ -f "$B/uInitrd" ] || cp -a /boot/uInitrd "$B/uInitrd" 2>/dev/null || true
    # só a linha de comando do kernel (APPEND); o arquivo do Device Tree (FDT) não é tocado
    sed -i -E '/^APPEND=/{
      s/ video=HDMI-A-1:[^ ]*//; s/ plymouth\.enable=0//; s/ zswap\.enabled=[^ ]*//g
      s/ (quiet|splash|plymouth\.ignore-serial-consoles|loglevel=[0-9]|vt\.global_cursor_default=0|logo\.nologo)//g
      s/$/ video=HDMI-A-1:1280x720@60e zswap.enabled=0 quiet splash plymouth.ignore-serial-consoles loglevel=3 vt.global_cursor_default=0 logo.nologo/
    }' /boot/uEnv.txt
    grep '^APPEND=' /boot/uEnv.txt | grep -o 'video=[^ ]*'
    plymouth-set-default-theme btv
    update-initramfs -u >/dev/null
    echo "backup do boot anterior em $B"
  else
    aviso "/boot/uEnv.txt não encontrado: splash e 720p não configurados (o resto funciona)"
  fi
fi

etapa "Pronto"
cat <<EOF
Reinicie o aparelho:   sudo reboot
Ele liga direto no $([ $LAUNCHER = 1 ] && echo "launcher (atalhos: $ATALHOS)" || echo EmulationStation). Coloque os jogos no cartão JOGOS (veja LEIA-ME.txt nele).
Controle: botão Xbox abre o menu do RetroArch; segurar 5 s fecha o jogo.
EOF
