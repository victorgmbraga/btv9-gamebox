# BTV9 Game Box

Transforma a TV box **BTV9 / B9** (Amlogic S905X, GPU Mali-450 e 1 GB de RAM) em um console de jogos e mídia.
O aparelho liga direto em um menu em português, sem desktop, e você navega com o controle de jogo ou o controle
remoto original.

O menu e os aplicativos de mídia usam **1080p**. Ao abrir um jogo, a saída HDMI muda para **720p a 60 Hz**
para preservar o desempenho e ampliar os jogos de 240p exatamente 3 vezes, com pixels nítidos.
Alguns jogos 3D usam resolução interna menor.

## Como instalar

1. [Inicie o Armbian pelo microSD](docs/01-armbian.md) com **Debian 13 (trixie) ARM64, sem desktop**.
   Crie uma conta comum no primeiro acesso. Dá para testar pelo cartão e manter o Android na memória interna.
   Se decidir instalar na memória interna, faça um backup antes. Reserve cerca de uma hora para essa etapa.
2. [Prepare o cartão de jogos ou pendrive](docs/03-cartao-de-jogos.md) em **exFAT** com o rótulo **`JOGOS`**.
   Se o Armbian estiver no microSD, use um pendrive para os jogos.
3. Com o aparelho conectado à internet, rode o [instalador](docs/02-instalador.md) **no BTV9**, pelo terminal ou por SSH
   (cerca de 20 minutos). O comando abaixo instala o EmulationStation. Para usar o [launcher próprio](docs/12-launcher.md),
   acrescente `--launcher` ao comando `sudo ./install.sh`.

```bash
sudo apt install -y git
git clone https://github.com/victorgmbraga/btv9-gamebox.git
cd btv9-gamebox && sudo ./install.sh && sudo reboot
```

O instalador monta o cartão em `/media/JOGOS` e cria as pastas. Se conectar o cartão depois, rode o instalador
novamente. Por padrão, ele preserva os controles e as opções dos jogos que você já configurou.

## Qual menu usar?

| Menu | Quando escolher |
|---|---|
| [EmulationStation](https://github.com/victorgmbraga/emulation-station-btv9) **(padrão)** | Lista as ROMs do cartão automaticamente por console, com favoritos e coleções. |
| [Launcher próprio](docs/12-launcher.md) | Mostra só os [atalhos](files/launcher/atalhos.conf) que você define em `~/.config/btv9-launcher/atalhos.conf`. |

Os dois menus têm a mesma tela inicial em estilo TV box e permitem configurar o Wi-Fi e procurar atualizações.
No EmulationStation, a opção **Interface** também oferece o carrossel em pixel art do tema minui (640×360 ampliado 3×).

No [teste com 52 atalhos](docs/12-launcher.md#números), o launcher usou
**26 MB de RAM** e o EmulationStation, **49 MB**. O launcher sai da memória enquanto o jogo roda.
O EmulationStation fica instalado como reserva e assume se o launcher falhar cinco vezes em um minuto.

**Para voltar ao menu**, segure o botão Xbox por 5 s, o Home do 8BitDo por 1,5 s ou o Home do controle remoto
por 3 s. No remoto, segure Power por 5 s para desligar. Veja os [controles USB testados](docs/04-controles.md)
e o [mapa do controle remoto](docs/09-controle-remoto.md). O Bluetooth integrado não funciona nesta placa.

## Jogos

A instalação padrão inclui o **RetroArch** para NES, SNES, Game Boy, Game Boy Color, Game Boy Advance,
Master System, Mega Drive, Sega CD, PC Engine/CD, PlayStation, Atari 2600 e fliperama (FBNeo e MAME 2003/Plus).
Também inclui OpenTTD e aventuras do ScummVM. Com o cartão conectado, o instalador prepara Doom (Freedoom),
Quake (LibreQuake) e Cave Story.

Para **Nintendo 64**, [compile no PC](docs/06-compilar.md) o emulador independente
[mupen64plus](build/build-mupen64plus.sh). O [guia do cartão](docs/03-cartao-de-jogos.md) lista as pastas,
os formatos de ROM e as BIOS de cada sistema.

Há também [jogos nativos opcionais](docs/05-jogos-nativos.md), compilados no PC. O guia detalha os arquivos
necessários, o desempenho medido e o que ainda falta testar.

| Jogo | O que você precisa fornecer |
|---|---|
| [Super Mario 64](docs/05-jogos-nativos.md#super-mario-64) e [Banjo-Kazooie](docs/05-jogos-nativos.md#banjo-kazooie) | A ROM do respectivo cartucho de Nintendo 64 |
| [Super Mario World, Super Metroid e Zelda: A Link to the Past](docs/05-jogos-nativos.md#super-mario-world-super-metroid-e-zelda-a-link-to-the-past) | A ROM americana do respectivo cartucho de Super Nintendo |
| [Perfect Dark](docs/05-jogos-nativos.md#perfect-dark) | A ROM americana do cartucho de Nintendo 64 |
| [Mario Party 1, 2 e 3 (Trinity)](docs/05-jogos-nativos.md#mario-party-1-2-e-3-trinity) | As três ROMs americanas para reunir os tabuleiros e minijogos em um só programa |
| [Tomb Raider 1, 2 e 3 (OpenLara)](docs/05-jogos-nativos.md#tomb-raider-openlara) | Os dados de cada jogo de PC ou PlayStation que quiser jogar |
| [Need for Speed Underground 2 (VitaU2)](docs/05-jogos-nativos.md#need-for-speed-underground-2-vitau2) · experimental | A versão 1.2 instalada no PC |
| [Crash Bandicoot: The Wrath of Cortex](docs/05-jogos-nativos.md#crash-bandicoot-the-wrath-of-cortex-protótipo) (NuWorld) · protótipo | A imagem do disco de PlayStation 2 |
| [Diablo e Hellfire](docs/05-jogos-nativos.md#diablo-e-hellfire) (DevilutionX) | Os arquivos `.mpq` do jogo de PC |
| [WipEout](docs/05-jogos-nativos.md#wipeout) | Os dados do disco de PlayStation |
| [GTA 2](docs/05-jogos-nativos.md#gta-2) | O instalador gratuito da edição Rockstar Classics |
| [re3](docs/05-jogos-nativos.md#re3) e [reVC](docs/05-jogos-nativos.md#revc) | A pasta do respectivo projeto e os dados do jogo de PC |

**O repositório não inclui ROMs, BIOS nem dados de jogos comerciais.** Use suas próprias cópias.

## TV e mídia

- **[Kodi](docs/08-kodi.md)** vem instalado em português. YouTube, Netflix e Prime Video exigem complementos
  configurados à parte. A opção `--kodi-filmes` prepara uma tela de filmes e séries no estilo do Stremio.
- **[YouTube sem o Kodi](docs/08-kodi.md#youtube-sem-o-kodi-loveseat)** usa o Loveseat, derivado do CatTube.
  Com o player próprio, chega a **1080p60 pelo cabo**. No Wi-Fi, vídeos de 60 quadros/s ficam em **720p60**
  e os demais podem chegar a 1080p.
- **[Nuvio](docs/11-nuvio.md)** tem interface em **1080p a 60 quadros/s** e reproduz vídeo em até 1080p
  pelo decodificador do S905X. Sem um complemento de fontes do Stremio, só aparece o catálogo.

O Loveseat e o Nuvio são opcionais e exigem [compilação no PC](docs/06-compilar.md). Para deixar o Kodi de fora,
use `--sem-kodi` toda vez que rodar o instalador. Essa opção não instala o Nuvio.

## Manutenção

- Consulte as [opções do instalador](docs/02-instalador.md) para dispensar os emuladores de console
  (`--so-nativos`), pular os jogos gratuitos (`--minimo`) ou manter a configuração de inicialização (`--sem-boot`).
  Assim como `--sem-kodi`, essas opções precisam ser repetidas a cada execução. A escolha do launcher fica salva.
- O instalador mantém os pacotes do kernel em `hold` e preserva o U-Boot, o Device Tree e os GPIOs.
  Antes de ajustar a linha `APPEND` de `/boot/uEnv.txt`, salva uma cópia em `/root/btv9-backup-boot/`.
  A [atualização manual do kernel](docs/10-kernel.md) permite voltar à versão anterior.
- Os logs ficam na RAM e somem ao reiniciar. Consulte os [problemas conhecidos](docs/07-problemas.md)
  e o [histórico de testes e decisões](docs/historico.md).

## Estrutura

```text
install.sh            instalador executado no BTV9
files/rootfs/         scripts, serviços, permissões e imagem de abertura
files/home/           configurações do usuário para os menus, jogos e aplicativos
files/cartao/         instruções copiadas para o cartão de jogos
files/launcher/       modelo da lista de atalhos
theme/minui/          tema do EmulationStation
launcher/             código do menu próprio (C++17, OpenGL ES 2 e KMS)
build/                scripts de compilação para ARM64 no PC com Docker
build/patches/        patches gerais e ajustes por jogo em jogos/
tools/                organização de ROMs, conferência de romsets, ícones e checagem de publicação
docs/                 guias de instalação, uso e manutenção
```

## Licenças

- Scripts, configurações, documentação e código do launcher seguem a [licença MIT](LICENSE), com as exceções abaixo.
- O tema [minui](theme/minui/LEIA-ME.txt) adapta o design do MinUI (Shaun Inman) e o tema
  [minui-menu-es-de](https://github.com/anthonycaccese/minui-menu-es-de) (Anthony Caccese) sob
  **CC BY-NC-SA 4.0**, para uso não comercial. A fonte Press Start 2P usa a SIL OFL 1.1.
- O launcher usa imagens e ícones do EmulationStation (MIT), a fonte Figtree (SIL OFL 1.1),
  a `stb_image` (domínio público) e a `nanosvg` (zlib).
- [`build/mptrinity/`](build/mptrinity/) segue a GPL-3.0 e [`build/vitau2/`](build/vitau2/) segue a GPL-3.0 ou posterior.
  Os patches em `build/patches/` seguem as licenças dos projetos a que se aplicam. O WipEout é um projeto sem licença: aqui só há ajustes nossos.
- Os programas baixados pelo instalador têm licenças próprias. Alguns núcleos, como FBNeo e MAME 2003,
  proíbem o uso comercial.
- Super Mario 64 e Banjo-Kazooie são marcas e obras da Nintendo/Rare. Compile esses jogos, o Mario Party Trinity
  e os demais jogos de cartucho a partir das suas cópias, para uso pessoal. Não distribua os binários gerados.
