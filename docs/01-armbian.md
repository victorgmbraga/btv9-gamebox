# 1. Armbian no BTV9

O BTV9 sai de fábrica com Android 6 e liga primeiro pelo **cartão SD** (depois USB, depois a memória
interna eMMC). Então dá para testar o Armbian pelo cartão sem tocar no Android, e só depois decidir se
instala na eMMC.

Este projeto foi feito e testado com:

| | |
|---|---|
| Aparelho | BTV9 / B9 (placa p212, Amlogic S905X, 1 GB de RAM, eMMC de 16 GB) |
| Sistema | Armbian do [ophub/amlogic-s9xxx-armbian](https://github.com/ophub/amlogic-s9xxx-armbian), Debian 13 (trixie), servidor (sem desktop) |
| Kernel | 6.12.116-ophub (o 6.12.103 às vezes trava ao reiniciar) |
| Device Tree | `meson-gxl-s905x-p212.dtb` — modelo **109** (`T95, XiaoMI-3S, X96, BTV9`) na lista do ophub |

## 1.1 Gravar o cartão

1. Baixe a imagem **s905x**, **trixie**, kernel **6.12.y**, versão *server*, nos
   [releases do ophub](https://github.com/ophub/amlogic-s9xxx-armbian/releases)
   (arquivo `Armbian_*_amlogic_s905x_trixie_6.12.*_server_*.img.gz`).
2. Grave num cartão microSD (16 GB ou mais) com o [balenaEtcher](https://etcher.balena.io/) ou
   Raspberry Pi Imager ("usar imagem personalizada").
3. Na partição `BOOT` do cartão, confira que o `uEnv.txt` aponta para o Device Tree do BTV9:
   `FDT=/dtb/amlogic/meson-gxl-s905x-p212.dtb`.

## 1.2 Primeiro boot pelo cartão

1. Com o aparelho desligado, coloque o cartão, ligue HDMI, um teclado USB e o cabo de rede (ou configure o
   Wi-Fi depois com `nmtui`).
2. Ligue na tomada. Se ele abrir o Android em vez do Armbian, o boot por cartão ainda não foi ativado nesse
   aparelho: desligue, segure o botão de reset (dentro do furo do conector AV, com um palito) e ligue a
   tomada segurando por ~5 s. Os relatos de BTV9 que funcionaram estão em
   [ophub/amlogic-s9xxx-armbian#3256](https://github.com/ophub/amlogic-s9xxx-armbian/issues/3256).
3. No primeiro login (usuário `root`, senha `1234`) o Armbian pede uma senha nova para o root e cria uma
   conta comum. **Essa conta comum é a que vai rodar os jogos.** Escolha senhas suas.
4. Atualize: `apt update && apt full-upgrade`. Para o kernel recomendado: `armbian-update` (kernel
   6.12.113 ou mais novo).

> O instalador deste projeto deixa os pacotes do kernel em `hold` depois disso — kernel, Device Tree e
> u-boot não mudam mais sozinhos. Para atualizar o kernel depois, use o processo de [docs/10](10-kernel.md).

## 1.3 Backup da memória interna (antes de qualquer coisa)

A eMMC tem o Android original. Faça uma cópia inteira antes de instalar algo nela. Do PC (Linux/macOS),
com o aparelho ligado pelo cartão e acessível por SSH:

```bash
B9=root@IP-DO-APARELHO
ssh $B9 lsblk                                   # mmcblk2 = eMMC (~16 GB), mmcblk1 = cartão
for d in mmcblk2boot0 mmcblk2boot1; do ssh $B9 "dd if=/dev/$d bs=1M status=none" > $d.img; done
ssh $B9 'dd if=/dev/mmcblk2 bs=4M status=none | zstd -T4 -3 -q' > mmcblk2.img.zst
shasum -a 256 mmcblk2*.img* > backup.sha256
```

Confira com `lsblk` no aparelho que `mmcblk2` é mesmo a eMMC (16 GB) e `mmcblk1` o cartão. A cópia leva
~1 h e ocupa ~11 GB.

## 1.4 Instalar na eMMC (opcional, apaga o Android)

Rodar pela eMMC deixa o cartão livre para os jogos e é mais rápido. O bootloader de fábrica continua
o mesmo (o `armbian-install` sem `-m yes` não troca o u-boot), e o cartão continua tendo prioridade no boot,
então um cartão de recuperação sempre funciona.

```bash
armbian-install -m no -a no      # escolha o modelo 109 e ext4
```

Desligue, tire o cartão e ligue: deve subir pela eMMC (`findmnt /` mostra `mmcblk2p2`).

Depois disso o cartão pode virar o **cartão de jogos** (docs/03). Próximo passo: [o instalador](02-instalador.md).
