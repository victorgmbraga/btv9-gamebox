# BTV9 Game Box

Transforma uma TV box **BTV9 / B9** (Amlogic S905X, 1 GB, GPU Mali-450) num videogame que liga direto
numa interface de jogos, controlada só pelo controle:

- **EmulationStation** ([fork próprio](https://github.com/victorgmbraga/emulation-station-btv9), em português,
  modo pixel 640x360, menu de Wi-Fi e atualização pelo próprio menu) com o tema **minui**; ou, no lugar dele, o
  **launcher** deste repositório: mesmo visual, metade da memória e só os atalhos que você escreve
  (ver [docs/12-launcher.md](docs/12-launcher.md));
- **RetroArch** com NES, SNES, Game Boy/Color/Advance, Master System, Mega Drive, Sega CD, PC Engine/CD,
  PlayStation, Atari 2600 e fliperama (FBNeo e MAME 2003);
- **jogos nativos**: Doom (Freedoom), Quake (LibreQuake), Cave Story, OpenTTD e aventuras do
  ScummVM — todos livres ou gratuitos — e, a partir do **seu** cartucho,
  Super Mario 64 e Banjo-Kazooie;
- **TV e mídia**: Kodi em português direto na tela, com YouTube, Netflix e Prime Video pelos complementos e,
  opcionalmente, uma tela de filmes e séries no estilo do Stremio (ver [docs/08-kodi.md](docs/08-kodi.md)); se você
  compilar, também o **Nuvio**, um app de filmes e séries que usa complementos do Stremio e toca 1080p pelo decodificador
  do aparelho (ver [docs/11-nuvio.md](docs/11-nuvio.md));
- **controle remoto original** (2.4 GHz → infravermelho) funcionando como teclado, com Power só
  desligando se segurado 5 s e Home segurado 3 s voltando ao menu de jogos (ver [docs/09-controle-remoto.md](docs/09-controle-remoto.md));
- imagem de abertura no boot; menu, Kodi e YouTube em 1920x1080 (o menu no estilo TV box; o carrossel em pixel art 640x360 ampliado 3x continua como opção) e jogos
  em 1280x720; sem interface gráfica pesada (direto em KMS), log só na RAM e serviços desnecessários desligados:
  ~100 MB de RAM com o menu aberto.

Nenhum jogo comercial, ROM ou BIOS vem neste repositório.

## Como instalar

| Passo | Guia | Tempo |
|---|---|---|
| 1. Gravar o Armbian num cartão, ligar por ele, fazer backup e (opcional) instalar na memória interna | [docs/01-armbian.md](docs/01-armbian.md) | ~1 h |
| 2. Rodar o instalador no aparelho | [docs/02-instalador.md](docs/02-instalador.md) | ~20 min |
| 3. Preparar o cartão de jogos | [docs/03-cartao-de-jogos.md](docs/03-cartao-de-jogos.md) | — |
| 4. Controles e menus | [docs/04-controles.md](docs/04-controles.md) | — |
| 5. Super Mario 64, Banjo-Kazooie e outros jogos nativos | [docs/05-jogos-nativos.md](docs/05-jogos-nativos.md) | ~1 h |
| 6. Compilar no PC (EmulationStation, núcleos, jogos) | [docs/06-compilar.md](docs/06-compilar.md) | — |
| Kodi e CatTube (YouTube) | [docs/08-kodi.md](docs/08-kodi.md) | — |
| Nuvio (filmes e séries com complementos do Stremio) | [docs/11-nuvio.md](docs/11-nuvio.md) | ~30 min |
| Launcher: o menu próprio, com atalhos escritos à mão (opcional) | [docs/12-launcher.md](docs/12-launcher.md) | — |
| Problemas conhecidos | [docs/07-problemas.md](docs/07-problemas.md) | — |
| Atualizar o kernel (manual, com volta) | [docs/10-kernel.md](docs/10-kernel.md) | — |
| Histórico: o que foi tentado e por quê | [docs/historico.md](docs/historico.md) | — |

Resumo, para quem já tem o Armbian rodando:

```bash
sudo apt install -y git
git clone https://github.com/victorgmbraga/btv9-gamebox.git
cd btv9-gamebox && sudo ./install.sh
sudo reboot
```

## Regras do projeto

- **u-boot e GPIO não são modificados.** Os pacotes do kernel ficam em `hold`; o instalador
  só mexe na linha de comando do kernel (`APPEND` do `/boot/uEnv.txt`, com backup) para a imagem de abertura
  e os 720p — use `--sem-boot` para pular isso.
- Só pacotes do Debian 13 (trixie); o que não existe nele é compilado para ARM64 (ver docs/06).
- Desempenho e memória primeiro: nada roda em segundo plano além do necessário.

## Estrutura

```
install.sh        instalador (roda no aparelho)
files/rootfs/     arquivos copiados para / (scripts em /opt/btv9, serviços, sudoers, splash)
files/home/       configurações do EmulationStation, RetroArch e jogos (vão para a pasta do usuário)
files/cartao/     LEIA-ME.txt do cartão de jogos
files/launcher/   modelo da lista de atalhos do launcher
theme/minui/      tema do EmulationStation
launcher/         código do launcher (C++, OpenGL ES 2, direto no KMS)
build/            compilação no PC via Docker (ES, launcher, núcleos libretro, Super Mario 64, Banjo-Kazooie, re3, reVC, Nuvio);
                  patches gerais em build/patches/ e de jogos específicos em build/patches/jogos/
tools/            ferramentas do PC (organizar ROMs, conferir romsets, gerar ícones, checagem de publicação)
docs/             guias
```

## Licenças

- Scripts, configurações e documentação deste repositório: [MIT](LICENSE).
- Tema `theme/minui`: adaptação do design do MinUI (Shaun Inman) e do tema
  [minui-menu-es-de](https://github.com/anthonycaccese/minui-menu-es-de) (Anthony Caccese), sob
  **CC BY-NC-SA 4.0** — uso não comercial (ver `theme/minui/LEIA-ME.txt`). Fonte Press Start 2P: SIL OFL 1.1.
- `launcher/`: MIT, com as imagens e os ícones do EmulationStation (MIT), a fonte Figtree (SIL OFL 1.1), a `stb_image`
  (domínio público) e a `nanosvg` (zlib).
- Os patches em `build/patches/` seguem a licença dos projetos a que se aplicam.
- Programas baixados pelo instalador (RetroArch, núcleos libretro, jogos) têm as licenças dos seus autores;
  alguns núcleos (FBNeo, MAME 2003) proíbem uso comercial.
- Super Mario 64 e Banjo-Kazooie são marcas e obras da Nintendo/Rare: compile só a partir do seu próprio
  cartucho, para uso pessoal, e não distribua os binários gerados.
