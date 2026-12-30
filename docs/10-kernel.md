# 10. Atualizar o kernel

O atualizador do menu não mexe no kernel, de propósito: um kernel que não inicia deixa o aparelho sem
sistema para se consertar. A troca é manual, por SSH, com `/opt/btv9/kernel-update.sh`.

O script instala o kernel novo **ao lado** do atual e muda só as linhas `LINUX` e `INITRD` do `/boot/uEnv.txt`. O
kernel antigo continua em `/boot/zImage` e `/boot/uInitrd`, então voltar é restaurar um arquivo. Device Tree, u-boot
e os pacotes `*-ophub` (em `hold`) não mudam. Não use o `armbian-update`: ele sobrescreve o kernel atual.

## Antes de começar

- Tenha um **cartão ou pendrive com Armbian que dê boot**. Sem ele, um kernel que não inicia não tem conserto pelo
  próprio aparelho. O cartão de jogos não serve, porque não é bootável.
- Mantenha o cabo de rede ligado e a TV à vista.
- Só a série 6.12 é aceita. Mudar de série é outro trabalho, com teste próprio.

## Passo a passo

```bash
kernel-update.sh() { /opt/btv9/kernel-update.sh "$@"; }

kernel-update.sh status      # kernel em uso e o mais novo
kernel-update.sh verify      # guarde o resultado: é a referência do kernel atual
kernel-update.sh prepare     # baixa e confere; não altera o boot (ou: prepare 6.12.118)
kernel-update.sh install     # instala ao lado e aponta o boot para o novo
reboot
```

Depois do boot (~25 s), entre de novo por SSH:

```bash
/opt/btv9/kernel-update.sh verify
```

O `verify` confere HDMI, EDID, GPU, som, receptor do remoto, rede, cartão e menu. Ele não testa tudo.
Antes de confirmar, abra na TV um jogo com 3D (Super Mario 64), um emulador com som, use o controle remoto e o
Xbox, e reinicie uma vez: o kernel 6.12.103 só mostrava o defeito ao reiniciar.

Se estiver tudo certo:

```bash
/opt/btv9/kernel-update.sh confirm
```

## Voltar ao kernel anterior

Se o aparelho iniciou, mas algo ficou ruim:

```bash
/opt/btv9/kernel-update.sh rollback
reboot
/opt/btv9/kernel-update.sh clean     # depois do boot: apaga o kernel que não ficou
```

Se o aparelho **não iniciou** ou não aparece na rede:

1. Desligue, tire o cartão de jogos e coloque o cartão com Armbian (ou ligue pelo pendrive). A ordem de boot é
   SD → USB → memória interna.
2. Entre no sistema do cartão e restaure o arquivo:

   ```bash
   mkdir -p /mnt/b && mount /dev/disk/by-label/BOOT_EMMC /mnt/b
   cp /mnt/b/uEnv.txt.btv9-anterior /mnt/b/uEnv.txt && sync && umount /mnt/b
   ```

3. Desligue, recoloque o cartão de jogos e ligue. Depois do boot, rode `kernel-update.sh rollback` e
   `kernel-update.sh clean` para limpar o estado do teste.

## Observações

- O `dpkg` continua listando o kernel do pacote (6.12.116), mesmo com outro em uso. É esperado.
- O initramfs é gerado no aparelho, porque precisa conter a EDID da TV (ver docs/07). O script não usa o
  `update-initramfs`, cujo hook sobrescreveria `/boot/uInitrd`, que é a cópia de volta.
- Trocou de TV? Grave a EDID nova (docs/07) antes de atualizar o kernel.
- O `clean` nunca apaga o kernel em uso, o do pacote, o apontado pelo boot nem o de volta.
- O decodificador de vídeo corrigido (docs/08) é um módulo compilado para o kernel em uso. Depois de trocar de kernel,
  ajuste `KVER` e `COMMIT` em `build/build-meson-vdec.sh` e rode-o com `--deploy`. Sem isso, o kernel novo volta a
  abrir alguns vídeos sem imagem e a travar em alguns saltos no HEVC.
