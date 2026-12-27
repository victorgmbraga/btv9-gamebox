# 7. Problemas conhecidos

## Imagem fantasma (tela "lavada", barras claras, menu antigo aparecendo por baixo)

O framebuffer do BTV9 (KMS, `AR24`) tem canal alfa, e o OSD do Amlogic mistura pixels com alfa < 255 com a
camada de baixo. Programas OpenGL que deixam alfa < 255 na tela mostram uma imagem fantasma.

- EmulationStation: corrigido no fork (`glBlendFuncSeparate` com alfa fixo).
- RetroArch e launcher: não têm o problema (usam `XR24`).
- Super Mario 64: corrigido no patch (`glColorMask` sem alfa).
- ScummVM, Banjo-Kazooie, Mupen64Plus, GTA 2, re3 e reVC: `LD_PRELOAD=/opt/btv9/btv9-opaque.so` (ver
  `build/opaque/btv9-opaque.c`): intercepta `DRM_IOCTL_MODE_ADDFB2` na criação do swapchain e troca `AR24` por `XR24`
  (custo zero por quadro na GPU). O ScummVM precisa de `--gfx-mode=opengl` (já está no `scummvm.sh`).

Para um programa novo com o problema: `LD_PRELOAD=/opt/btv9/btv9-opaque.so programa`.

O Nuvio é a exceção: o vídeo fica atrás da interface, então ele precisa do alfa. O chip mistura cor × alfa + vídeo × (1 − alfa),
e o OpenGL costuma entregar a cor já multiplicada, o que deixa um contorno escuro nas letras. A correção é dividir a cor pelo
alfa antes de mostrar ([11-nuvio.md](11-nuvio.md)). O bit do chip para cor já multiplicada (`VPP_OSD1_ALPHA_PREMULT`) não serve:
deixa a imagem toda rosada.

## Preto acinzentado (o fundo preto do menu aparece cinza-escuro)

Se a captura da tela mostra preto de verdade (`ffmpeg -f kmsgrab`, formato `bgra`) mas a TV mostra cinza, o problema está
no HDMI: o kernel não reconheceu a TV, trata a saída como DVI (monitor de computador), usa um 1280x720 que não é o
padrão de TV e não envia o aviso de faixa de cor (AVI InfoFrame). A TV então interpreta o preto como cinza-escuro.

Para conferir:

```bash
wc -c < /sys/class/drm/card0-HDMI-A-1/edid   # 0 = a EDID da TV foi descartada
dmesg | grep -i edid                          # ex.: "EDID block 2 ... checksum is invalid"
```

Acontece com TVs recentes que têm EDID de 4 blocos (campo HF-EEODB): o HDMI do S905X lê os blocos 2 e 3
corrompidos e o kernel descarta tudo. A correção é gravar a EDID da TV num arquivo e mandar o kernel usá-lo:

```bash
apt install -y i2c-tools
python3 -I files/scripts/edid-tv.py          # lê os blocos 0 e 1 e grava /usr/lib/firmware/edid/btv9-tv.bin
cp -a /boot/uEnv.txt /boot/uEnv.txt.antes-edid.bak
sed -i -E '/^APPEND=/s#$# drm.edid_firmware=HDMI-A-1:edid/btv9-tv.bin#' /boot/uEnv.txt
update-initramfs -u                          # o arquivo precisa estar no initramfs (o vídeo sobe antes do disco)
```

O script também tira da EDID o timing padrão 1920x1080@60, quando a TV declara o 1080p de TV (VIC 16). O kernel o
transforma no 1080p de PC da VESA (sincronia negativa, sem VIC no aviso de vídeo), e o SDL e o Kodi usariam esse no
lugar do 1080p de TV. Sem o arquivo de EDID, o menu fica nesse 1080p de PC; a imagem costuma sair igual.

Depois de reiniciar, `/sys/class/drm/card0-HDMI-A-1/edid` deve ter 256 bytes. O arquivo vale só para aquela TV:
ao trocar de TV, rode o script de novo (ou tire o `drm.edid_firmware=` do `uEnv.txt`). Para desfazer:
`cp /boot/uEnv.txt.antes-edid.bak /boot/uEnv.txt && update-initramfs -u`. Se a TV não tiver HF-EEODB e a EDID
continuar vazia, a causa é outra; a opção "Nível de preto HDMI" = Baixo na TV contorna o sintoma.

## Som falha num jogo e funciona no resto

O HDMI recusa taxas de áudio abaixo de 32 kHz (no `dmesg`: `Creating IEC958 channel status failed -22`), mas o
driver não avisa isso ao ALSA, então o programa que pede uma taxa baixa (ex.: Banjo-Kazooie) fica sem som. O
`/etc/asound.conf` do instalador converte tudo para 48 kHz no dispositivo padrão; um programa que abra `hw:0,0`
direto continua com o problema.

## Texturas tremendo ou em blocos no Banjo-Kazooie

A GPU calcula os pixels com números de 16 bits. O filtro de textura padrão do Lighthouse ("three-point", que
imita o N64) faz contas com as coordenadas de textura no shader, e em superfícies grandes elas perdem precisão:
a textura treme, forma blocos e escorrega com a câmera. Use o filtro linear (`gSettings.TextureFilter = 1` no
`lighthouse.cfg.json`, com o jogo fechado), que já vem na configuração do instalador. Também fica mais rápido.

## Super Mario 64 lento em algumas áreas, com o som picotando

O filtro de textura "three-point" (`texture_filtering 2` em `~/.local/share/sm64ex/sm64config.txt`) pesa demais
na GPU a 1280x720: o quadro passa de 33 ms e, com a sincronia vertical, cai direto para 20 fps; o som é gerado no
mesmo ritmo e picota. Use `texture_filtering 1` (linear), com o jogo fechado.

## Bluetooth

O chip BCM43362 da placa não responde (timeout -110 no `dmesg`). O instalador bloqueia os módulos; use
controle USB.

## Reinício trava às vezes

Relatado com o kernel 6.12.103. Use 6.12.113 ou mais novo (`armbian-update` antes de rodar o instalador;
depois os pacotes do kernel ficam em `hold`).

## Logs

O log fica só na RAM (zero escrita na eMMC) e some ao reiniciar. Para investigar um travamento no boot:
`Storage=persistent` em `/etc/systemd/journald.conf.d/btv9.conf` temporariamente.

- EmulationStation: `journalctl -u emulationstation` e `~/.emulationstation/es_log.txt`
- Launcher, e o que os jogos abertos por ele escrevem: `journalctl -u btv9-launcher`
- Atualizações: `journalctl -t btv9-es-update`

## Pouca memória

São ~790 MB utilizáveis. O Armbian usa `zram` (swap comprimida na RAM), configurado pelo instalador em `lz4` com
`vm.page-cluster=0` e `zswap.enabled=0` (evita compressão dupla `zswap` + `zram` no kernel 6.12).

## Wi-Fi

O menu WI-FI usa o NetworkManager. Redes configuradas antes pelo netplan do Armbian
(`/etc/netplan/*.yaml`) não aparecem como "salvas" no menu; conecte de novo pelo menu e apague a do netplan.

Quedas em sequência (`CTRL-EVENT-DISCONNECTED ... reason=0 locally_generated=1` a cada poucos segundos e
`ASSOC-REJECT ... status_code=16`) são o chip deixando de ouvir o roteador, não o roteador expulsando a caixa.
Numa dessas, a troca de ponto de acesso feita pelo próprio firmware gerou avisos `WARNING ... net/wireless/sme.c`
e o NetworkManager terminou em `no-secrets`, bloqueando a reconexão automática até alguém reconectar pelo menu.
Por isso o instalador desliga essa troca (`roamoff=1`, vale após reiniciar) e o `btv9-wifi-watchdog` reativa a
rede salva depois de 90 s desconectado. Ver o que ele fez: `journalctl -t btv9-wifi`.

## "mmc_erase: erase error -110" / "I/O error ... (DISCARD)" no cartão

Vem do `fstrim` semanal: o cartão não termina o apagamento de blocos livres no tempo que o kernel espera. Não
afeta os dados (uma leitura completa com `unzip -t` nas ROMs não achou erro). O instalador põe
`X-fstrim.notrim` na linha do cartão no `/etc/fstab`, para o `fstrim` limpar só a eMMC.
