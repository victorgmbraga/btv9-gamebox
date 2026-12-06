# 2. Instalador

No aparelho (pelo teclado ou por SSH), como root:

```bash
apt install -y git
git clone https://github.com/victorgmbraga/btv9-gamebox.git
cd btv9-gamebox
./install.sh
reboot
```

Opções:

| Opção | Efeito |
|---|---|
| `--usuario NOME` | conta que roda o EmulationStation (padrão: a conta comum criada no 1º boot, UID 1000) |
| `--minimo` | só emuladores; sem Doom, ScummVM, OpenTTD nem downloads de jogos |
| `--sem-boot` | não mexe no `/boot` (fica sem imagem de abertura e na resolução que a TV pedir) |
| `--sem-baixar` | não baixa LibreQuake nem Cave Story |
| `--reconfigurar` | volta as configurações da pasta do usuário (ES, RetroArch, jogos) ao padrão do repositório |
| `--kodi-filmes` | Kodi com filmes e séries no estilo do Stremio: Arctic Fuse 2, TMDb Helper e Jacktook ([docs/08-kodi.md](08-kodi.md#filmes-e-séries-opcional)) |

Pode rodar de novo a qualquer momento (`git pull && ./install.sh`): os arquivos do sistema são atualizados
(o original de cada arquivo substituído fica como `*.antes-btv9`); na pasta do usuário ele só cria o que
falta, então controles configurados e opções dos jogos não se perdem.

## O que ele faz

1. **Confere** Debian 13, ARM64 e S905X.
2. **Pacotes do Debian**: RetroArch + núcleos NES/SNES/GB/GBA/Mega Drive, bibliotecas do EmulationStation,
   Plymouth, jogos livres. Coloca os pacotes `*-ophub` (kernel, Device Tree) em `hold`.
3. **Conta do usuário**: grupos `audio video input render ...`; tira `disk`, `docker` e `dialout`.
4. **Arquivos** de `files/rootfs` → `/` e `files/home` → pasta do usuário:

   | Onde | O quê |
   |---|---|
   | `/opt/btv9/ra.sh` | abre um jogo no RetroArch (procura o núcleo compilado antes do do Debian; troca MAME 2003 → 2003-Plus para os jogos de `mame2003plus.txt`) |
   | `/opt/btv9/xbox-hold-exit.py` + `btv9-hold-exit.service` | segurar o botão Xbox 5 s (Home do 8BitDo: 1,5 s) ou o Home do controle remoto 3 s fecha qualquer jogo ou app |
   | `/opt/btv9/wifi.sh` | backend do menu WI-FI do EmulationStation (nmcli) |
   | `/opt/btv9/wifi-watchdog.sh` + `btv9-wifi-watchdog.service` | reativa a rede salva quando o NetworkManager desiste de reconectar |
   | `/opt/btv9/es-update.sh` + `btv9-es-update.timer` | baixa versões novas do EmulationStation do GitHub (instala no próximo início; volta sozinho se a nova cair) e atualiza o Debian pelo menu |
   | `/opt/btv9/nativos/*.sh` | lançadores do sistema "Jogos nativos" |
   | `emulationstation.service` (+ `.d/`) | liga direto no ES no tty1, como o usuário; espera o cartão; cria o volume "Master" |
   | `/etc/asound.conf` | volume por software (a saída HDMI não tem volume de hardware) |
   | `/etc/sudoers.d/btv9-*` | o ES pode desligar, reiniciar, mexer no Wi-Fi e atualizar — só esses comandos |
   | `journald.conf.d`, `apt-daily*.d`, `man-db*.d` | log só na RAM; tarefas do apt com prioridade mínima e 40 min depois de ligar |
   | `modprobe.d/btv9-no-bluetooth.conf` | o Bluetooth desta placa não funciona (timeout); fica desligado |
   | `modprobe.d/btv9-brcmfmac.conf` | o firmware do Wi-Fi não troca de ponto de acesso sozinho (`roamoff=1`) |
   | `/usr/share/plymouth/themes/btv` | imagem de abertura |
   | `~/.emulationstation`, `~/.config/retroarch` | sistemas, controles, menu RGUI com as cores do tema, opções de cada núcleo |

5. Compila `/opt/btv9/btv9-opaque.so` (um arquivo C) — ver docs/07, "imagem fantasma".
6. **Núcleos** que o Debian não tem (PCSX ReARMed, FBNeo, MAME 2003/Plus, Stella, PCE Fast,
   Genesis Plus GX com CHD, NXEngine, TyrQuake): baixa do
   [buildbot do libretro](https://buildbot.libretro.com/nightly/linux/aarch64/latest/) para
   `/usr/local/lib/libretro`. Para usar versões compiladas por você, veja docs/06.
7. **EmulationStation**: baixa o release mais novo do [fork](https://github.com/victorgmbraga/EmulationStation/releases)
   para `/opt/emulationstation`.
8. **Cartão de jogos** `JOGOS` no `/etc/fstab` (`/media/JOGOS`), cria as pastas e copia o Freedoom.
9. **Jogos livres** para o cartão: LibreQuake e Cave Story.
10. Só deixa em "Jogos nativos" o que está instalado.
11. **Serviços**: liga ES, hold-exit e o timer de atualização; desliga Bluetooth, rpcbind, NFS, vnstat, rsyslog.
12. **Boot**: tema do Plymouth, `video=HDMI-A-1:1280x720@60e` e `quiet splash` no `APPEND` do `uEnv.txt`
    (backup em `/root/btv9-backup-boot`), e refaz o initramfs. O console e os jogos ficam nesse 720p; o menu, o Kodi
    e o YouTube passam a 1080p ao abrir, e a TV troca de modo ao entrar e ao sair de um jogo.

## Desfazer

- Voltar um arquivo: `mv ARQUIVO.antes-btv9 ARQUIVO`.
- Boot como antes: `cp /root/btv9-backup-boot/uEnv.txt /boot/ && plymouth-set-default-theme -R armbian`.
- Login normal em vez do ES: `systemctl disable --now emulationstation`.
