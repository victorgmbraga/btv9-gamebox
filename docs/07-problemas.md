# 7. Problemas conhecidos

## Imagem fantasma (tela "lavada", barras claras, menu antigo aparecendo por baixo)

O framebuffer do BTV9 (KMS, `AR24`) tem canal alfa, e o OSD do Amlogic mistura pixels com alfa < 255 com a
camada de baixo. Programas OpenGL que deixam alfa < 255 na tela mostram uma imagem fantasma.

- EmulationStation: corrigido no fork (`glBlendFuncSeparate` com alfa fixo).
- RetroArch: não tem o problema (usa `XR24`).
- Super Mario 64: corrigido no patch (`glColorMask` sem alfa).
- SuperTuxKart, ScummVM e Banjo-Kazooie: `LD_PRELOAD=/opt/btv9/btv9-opaque.so` (ver
  `build/opaque/btv9-opaque.c`): antes de cada quadro, limpa só o alfa para 1. O ScummVM precisa de
  `--gfx-mode=opengl` para isso funcionar (já está no `scummvm.sh`).

Para um programa novo com o problema: `LD_PRELOAD=/opt/btv9/btv9-opaque.so programa`.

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
- Atualizações: `journalctl -t btv9-es-update`

## Pouca memória

São ~790 MB utilizáveis. O Armbian já usa zram (swap comprimida na RAM). SuperTuxKart é o jogo mais
pesado (~360 MB); com a configuração padrão dele a pista não cabe — o `config.xml` instalado deixa os
gráficos no mínimo.

## Wi-Fi

O menu WI-FI do EmulationStation usa o NetworkManager. Redes configuradas antes pelo netplan do Armbian
(`/etc/netplan/*.yaml`) não aparecem como "salvas" no menu; conecte de novo pelo menu e apague a do netplan.
