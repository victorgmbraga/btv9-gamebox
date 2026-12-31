# 12. Launcher (menu próprio, com atalhos escritos à mão)

Um menu pequeno, feito para esta caixa, que pode ficar no lugar do EmulationStation (ES). O visual e os menus de Wi-Fi,
atualização e desligar são os do estilo TV box do ES. A diferença é que ele **não procura jogos**: mostra só os atalhos que você
escreve num arquivo de texto, com todos os jogos numa página só, sem abas.

- **Use o launcher** se os seus jogos e aplicativos são poucos e escolhidos a dedo. Ele gasta metade da memória do ES e sai
  dela enquanto um jogo roda.
- **Fique no ES** (o padrão) se você usa emuladores e quer as ROMs do cartão listadas sozinhas.

## Instalar

No aparelho:

```bash
sudo ./install.sh --launcher       # junto com as opções que você já usa, como --so-nativos
sudo reboot
```

O instalador baixa o release `launcher-*` mais novo deste repositório, cria a lista de atalhos (o que não está instalado
começa comentado) e troca o menu que liga com o aparelho. Nas próximas vezes não precisa repetir a opção.

Para compilar em vez de baixar, rode no PC `BTV9_HOST=root@IP build/build-launcher.sh --deploy`
([06-compilar.md](06-compilar.md)) antes do `install.sh --launcher`.

O ES continua instalado: se o launcher cair 5 vezes em 1 minuto, o ES entra sozinho no lugar dele. O RetroArch também usa uma
fonte que vem com o ES.

**Voltar ao EmulationStation** (para usar o launcher de novo, troque os nomes):

```bash
sudo systemctl disable --now btv9-launcher
sudo systemctl enable --now emulationstation
```

## Atalhos

Ficam em `~/.config/btv9-launcher/atalhos.conf`, um por linha. O menu relê o arquivo assim que ele é salvo.

```
[Início]
YouTube | /opt/btv9/midia/YouTube.sh

[Jogos nativos]
Super Mario 64 | /opt/btv9/nativos/Super Mario 64.sh
Meu jogo | /home/user/jogos/meu-jogo.sh | /home/user/jogos/capa.png

[Doom]
Freedoom: Phase 1 | /opt/btv9/doom.sh /media/JOGOS/doom/freedoom1.wad
```

- **`[Início]`** são os aplicativos fixos da tela inicial, até 6. A fileira tem até 12 itens: os aplicativos, os últimos jogos
  abertos e, no fim, **Mais**. Ela desliza quando não cabe na tela.
- **As outras seções** são os jogos. **Mais** abre a página com todos eles juntos, em ordem alfabética. O nome da seção só
  serve para organizar o arquivo: não aparece no menu.
- **Comando:** um script ou programa, com os parâmetros. Um caminho com espaços só precisa de aspas quando há parâmetros:
  `Meu jogo | /opt/btv9/ra.sh snes9x "/media/JOGOS/snes/Meu jogo.sfc"`. Se o comando precisar de um `|`, ponha-o num script.
- **Imagem:** PNG ou JPEG, opcional. Sem ela, vale `media/<nome do arquivo>.png` ao lado do jogo (nos exemplos,
  `/opt/btv9/nativos/media/Super Mario 64.png` e `/media/JOGOS/doom/media/freedoom1.png`), que é onde o
  [baixar-telas.py](03-cartao-de-jogos.md#telas-dos-jogos) grava. Para um aplicativo, use um logotipo com fundo transparente.
- Linhas com `#` na frente são ignoradas. Uma linha errada também, com um aviso em `journalctl -u btv9-launcher`.

Para um jogo novo, basta um script como este. Ele roda como o usuário dos jogos, na pasta pessoal dele, com o som no máximo:

```sh
#!/bin/sh
. /opt/btv9/gpu-env.sh      # Mesa e SDL2 do BTV9
cd /media/JOGOS/nativos/meu-jogo && exec ./meu-jogo
```

Se um atalho terminar com erro em menos de 3 segundos, o menu avisa que não foi possível abrir.

## Botões e menus

| Controle | Controle remoto | Ação |
|---|---|---|
| A / B | OK / Voltar | abrir / voltar |
| Start | Menu | Interface, Wi-Fi, Procurar atualizações, Configurar controle e Sair |

- Fechar o jogo ou aplicativo aberto é igual: botão Xbox por 5 s ou Home do controle remoto por 3 s
  ([04-controles.md](04-controles.md#nos-jogos-retroarch)). O botão Xbox volta para onde você estava; o Home, para o começo da
  tela inicial.
- Controles no padrão do Linux (Xbox, PlayStation, 8BitDo) já funcionam. **Configurar controle** é para os outros.
- **Interface** tem o tempo até escurecer a tela (0 = nunca). O primeiro toque só acende.
- **Procurar atualizações** instala versões novas do launcher e dos pacotes do Debian. Se uma versão nova cair logo depois de
  instalada, a anterior volta sozinha. O ES não é atualizado enquanto não for o menu em uso.

## Arquivos

| Onde | O quê |
|---|---|
| `~/.config/btv9-launcher/atalhos.conf` | os atalhos (modelo: [files/launcher/atalhos.conf](../files/launcher/atalhos.conf)) |
| `~/.config/btv9-launcher/ajustes.conf` | minutos até escurecer a tela |
| `~/.config/btv9-launcher/controles.conf` | botões configurados pelo menu; apague para voltar ao padrão |
| `~/.local/state/btv9-launcher/recentes` | últimos jogos abertos |
| `/opt/btv9/launcher/` | o programa e a versão dele |
| `/opt/btv9/launcher.sh`, `btv9-launcher.service` | mantêm o launcher na tela e abrem os atalhos |

## O que ficou de fora

Só existe no ES: emuladores com ROMs listadas sozinhas, favoritos (Y), opções da lista (Select: ordenar, pular para uma letra,
editar dados), coleções, o carrossel em pixel art e a tela **Outras configurações**.

## Números

Medidos no aparelho em 2026-12-27, em 1920x1080, com 52 atalhos e o ES no estilo TV box:

| | Launcher | EmulationStation |
|---|---|---|
| Memória no menu | 26 MB | 49 MB |
| Memória com um jogo aberto | 0,3 MB (só o `launcher.sh`) | continua carregado |
| CPU parado | 0,0% e nenhum quadro desenhado | 1,8% de um núcleo |
| Tela inicial e grade | 60 quadros/s | 60 quadros/s |

Do início do programa ao primeiro quadro são 0,44 s; de ligar o aparelho até o menu, ~13 s.

## Mexer no código

Está em [`launcher/`](../launcher): C++17 com OpenGL ES 2, direto no KMS e no evdev, sem SDL. As fontes e os ícones vão dentro
do executável.

- `build/build-launcher.sh` compila para o aparelho; `--deploy` envia e `--rollback` volta à versão anterior.
- `make -C launcher teste` compila o `teste-launcher`, que desenha em memória, sem TV nem controle, e fotografa a tela a
  partir de um roteiro. No Debian 13, precisa de `g++ make pkg-config libfreetype-dev libgles-dev libegl-dev libgbm-dev
  libdrm-dev libgl1-mesa-dri libegl1`. Os comandos do roteiro estão no começo de `launcher/src/teste.cpp`:

  ```bash
  T=/tmp/teste; mkdir -p $T/run
  install -D files/launcher/atalhos.conf $T/.config/btv9-launcher/atalhos.conf
  HOME=$T RUNTIME_DIRECTORY=$T/run launcher/saida/teste-launcher fotos "@inicio start @menu"     # fotos/*.ppm
  ```

- Um push na `main` que mexa em `launcher/` compila e publica um release (`.github/workflows/launcher.yml`). Os aparelhos o
  baixam sozinhos, uma vez por dia, e instalam na próxima vez que o menu abrir. Num fork seu, troque o `REPO=` do launcher
  em `files/rootfs/opt/btv9/es-update.sh`.
