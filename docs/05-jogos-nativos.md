# 5. Jogos nativos

O sistema **Jogos nativos** lista os lançadores de `/opt/btv9/nativos`. No [launcher](12-launcher.md#atalhos), tire o `#`
da linha do jogo ou escreva uma. O instalador só deixa os que estão instalados; depois de instalar algo novo, rode
`sudo ./install.sh` outra vez.

| Jogo | Programa | Dados | Desempenho no BTV9 |
|---|---|---|---|
| Doom / Doom II | dsda-doom (software 640x400) | Freedoom (Debian, BSD) em `doom/` | 60 fps |
| Quake | núcleo TyrQuake (software 320x200) | LibreQuake 0.09 (BSD), baixado | ~54 fps |
| Cave Story | núcleo NXEngine | freeware (Pixel), baixado | 60 fps |
| Beneath a Steel Sky, Flight of the Amazon Queen, Drascula, Lure of the Temptress | ScummVM | pacotes do Debian (gratuitos) | ok |
| OpenTTD | OpenTTD (SDL software, 1280x720) | OpenGFX/OpenSFX/OpenMSX (Debian) | ok; controle vira mouse |
| **Super Mario 64** | sm64ex (OpenGL 2.1) | **seu cartucho** | 30 fps |
| **Banjo-Kazooie** | Lighthouse (renderizador adaptado para OpenGL 2.1) | **seu cartucho** | 30 fps em 640x360 |
| **Super Mario World** | smw (reescrito em C, SDL2) | **seu cartucho** | 60 fps |
| **Super Metroid** | sm (reescrito em C, SDL2) | **seu cartucho** | 60 fps |
| **Zelda: A Link to the Past** | zelda3 (reescrito em C, SDL2) | **seu cartucho** | 60 fps, em 16:9 |
| **Perfect Dark** | perfect_dark (OpenGL 2.1) | **seu cartucho** | 60 fps em 720x480; 40–55 em 720p |
| **Diablo e Hellfire** | DevilutionX (SDL2) | **sua cópia do jogo** (PC) | 60 fps no menu |
| **WipEout** | wipeout-rewrite (OpenGL ES 2) | **sua cópia do jogo** (PS1) | 60 fps em 720p |
| **GTA 2** | gta2_re nativo (SDL2 + OpenGL ES 2) | freeware (Rockstar Classics, 2004), baixado | 30 ticks/s, ~58 fps |
| **Crash: The Wrath of Cortex** (protótipo) | NuWorld (renderizador OpenGL 2.1 próprio) | **sua cópia do jogo** (ISO de PS2) | 34–60 fps em 640x360, 16:9 |
| **Tomb Raider 1, 2 e 3** | OpenLara (OpenGL ES 2) | **sua cópia do jogo** (PC ou PS1) | 60 fps em 720p (medido numa fase do primeiro) |
| **Mario Party 1, 2 e 3** | mario-party-trinity-recomp (OpenGL ES 2) | **seus cartuchos** (os três, americanos) | 30 fps, o do console |
| **Need for Speed Underground 2** (experimental) | VitaU2 (OpenGL ES 2) | **sua cópia do jogo** (PC, versão 1.2) | 30 fps travados em 960x540; menus a 60 |
| **re3** | re3 (OpenGL ES 2) | **sua cópia do jogo** (PC) | 30 fps em 640x360 |
| **reVC** | reVC (OpenGL ES 2) | **sua cópia do jogo** (PC) | 30 fps em 640x360 |

**Fases extras do Doom:** um pacote de fases (`.wad`) copiado para `doom/` abre sobre o jogo de base certo, que precisa estar na mesma
pasta. O `doom.sh` tem a lista dos que não são para o Doom II (SIGIL, REKKR, Chex Quest, Blasphemer e outros); sem os WADs
comerciais, a base é o Freedoom. No launcher, escreva um atalho para cada um.

Quake no QuakeSpasm (OpenGL) dava 8–20 fps na Mali-450; por isso o TyrQuake em software.

## Super Mario 64 e Banjo-Kazooie (a partir do seu cartucho)

Os dois são ports feitos por engenharia reversa: o código é livre, mas **os dados do jogo saem do ROM**,
que você precisa extrair do **seu** cartucho (por exemplo, com um leitor de cartuchos de N64). Nada disso
vem neste repositório, e o binário gerado do Super Mario 64 leva os dados dentro: é só para uso próprio, não
distribua.

A compilação é feita num PC/Mac com Docker (o BTV9 tem pouca memória para isso). Prepare o ambiente como
em [docs/06-compilar.md](06-compilar.md) e defina o endereço do aparelho:

```bash
export BTV9_HOST=root@IP-DO-APARELHO
```

### Super Mario 64

Precisa do ROM **americano** (SHA-1 `9bef1128717f958171a4afac3ed78ee2bb4e86ce`):

```bash
build/build-sm64.sh ~/caminho/sm64-us.z64 --deploy     # compila (~10 min) e instala em /opt/btv9/sm64
```

Saves e opções ficam em `~/.local/share/sm64ex`. O patch `build/patches/jogos/sm64ex/sm64ex-btv9.patch`:

- tira a imagem fantasma (alfa na tela);
- desenha numa imagem fora da tela de 640x360 com MSAA 4x e amplia para o modo da TV (como o Lighthouse).
  `BTV9_ALTURA=<linhas>` e `BTV9_MSAA=<amostras>` no lançador mudam isso; `BTV9_ALTURA=0` volta a desenhar
  direto na tela. Usa OpenGL 2.1 de desktop: no GLES2 do lima o MSAA não resolve as amostras;
- placar, textos, diálogos, menu de pausa e transições da fase são desenhados depois, direto na tela em 1280x720:
  cada pixel do N64 vira um quadrado de 3x3, nítido e uniforme (em 640x360 seriam 1,5 pixel e sairiam desiguais);
  as telas de escolha de arquivo e de estrela continuam na resolução interna;
- com o MSAA, as texturas recortadas (grades, folhagem) usam alpha-to-coverage em vez do corte seco;
- gera mipmaps das texturas repetidas, como chão e grades (menos moiré de longe); `BTV9_MIPMAP=0` desliga;
- troca o ruído do efeito de desaparecer (teletransporte) por dither ordenado: o original estoura a precisão da
  Mali-450 e o Mario sumia de uma vez;
- `BTV9_FPS=1` mostra o FPS no log.

Em `~/.local/share/sm64ex/sm64config.txt`, com o jogo fechado (ele grava o arquivo ao sair), use
`texture_filtering 1` (linear) ou `0` (pixels nítidos, como a interface). O valor 2 ("three-point") lê cada textura 3 vezes por pixel e, a 1280x720, deixa
a GPU no limite: em algumas áreas o jogo cai para ~20 fps e o som picota. Com 0 ou 1 fica em 30 fps. Não use
`fullscreen false` para desenhar em resolução menor: o SDL troca o modo da TV (ex.: 640x480 a 67 Hz), a imagem
fica esticada e a faixa de cor sai errada. Para isso servem `BTV9_ALTURA` e `BTV9_MSAA`.

### Banjo-Kazooie

```bash
build/build-lighthouse.sh --deploy                     # compila (~30 min) e instala em /opt/btv9/lighthouse
```

Os dados (`bk.o2r`) são gerados **no aparelho**, pelo próprio jogo, a partir do ROM. Copie o ROM e rode uma
vez como o usuário dos jogos, com o menu parado (no launcher, troque `emulationstation` por `btv9-launcher`):

```bash
scp "Banjo-Kazooie (USA) (Rev 1).z64" usuario@IP:~/.local/share/lighthouse/baserom.z64
# no aparelho:
sudo systemctl stop emulationstation
cd /opt/btv9/lighthouse && SHIP_HOME=~/.local/share/lighthouse SDL_VIDEODRIVER=kmsdrm ./Lighthouse ~/.local/share/lighthouse/baserom.z64
# espere aparecer ~/.local/share/lighthouse/bk.o2r (alguns minutos), feche com Ctrl+C
rm ~/.local/share/lighthouse/baserom.z64
sudo systemctl start emulationstation
```

Opções gráficas no `lighthouse.cfg.json` instalado (`CVars.gSettings`), escolhidas para a Mali-450:

| Opção | Valor | Por quê |
|---|---|---|
| `InternalResolution` | `0.5` (640x360) | em 1,0 cai para ~12 fps |
| `TextureFilter` | `1` (linear) | o filtro padrão "three-point" faz as texturas tremerem e formarem blocos (ver docs/07) |
| `InterpolationFPS` | `30` | a velocidade original; 60 dobra o trabalho da CPU e da GPU sem chegar a 60 |
| `MSAAValue` | `4` | antisserrilhado 4x, o modo que a Mali-450 tem; com 30 fps cabe com folga |

Controles como na versão do Xbox 360 (esquema "Modern" do Lighthouse, `gSettings.Controls.Scheme = 1`): A pula,
X ataca, Y e B são o C-cima e o C-baixo (agachado: ovo para a frente e para trás), LT ou RT agacha, RB centraliza a
câmera e o direcional direito gira a câmera (invertida na horizontal, `gEnhancements.Camera.InvertX`). Como no Xbox
360, as notas já pegas não voltam ao reentrar na fase (`gEnhancements.Gameplay.NoteRetention`).

O jogo grava esse arquivo ao sair: edite só com ele fechado. O instalador não substitui o arquivo de quem já
tem o jogo configurado; para pegar estes valores, mude as opções no menu do jogo ou no arquivo.

Depois de instalar qualquer um dos dois: `sudo ./install.sh` para o lançador aparecer.

## Super Mario World, Super Metroid e Zelda: A Link to the Past

Os três são reescritas em C feitas por [snesrev](https://github.com/snesrev) (MIT). Rodam sem emulador, a 60 quadros/s. O código é livre, mas
os dados saem do **seu** cartucho, sempre na versão americana:

```bash
export BTV9_HOST=root@IP-DO-APARELHO
build/build-snesrev.sh smw ~/caminho/smw.sfc --deploy          # SHA-1 6b47bb75d16514b6a476aa0c73a683a2a4c18765
build/build-snesrev.sh zelda3 ~/caminho/zelda3.sfc --deploy    # SHA-1 6d4f10a8b10e10dbe624cb23cf03b88bb8252973
build/build-snesrev.sh sm --deploy                             # Super Metroid: a ROM vai para o cartão, sem passar pelo script
scp ~/caminho/sm.smc root@IP-DO-APARELHO:/media/JOGOS/nativos/sm/sm.smc    # SHA-1 da957f0d63d14cb441d215462904c4fa8519c613
```

A compilação é cruzada e leva cerca de 1 minuto. O `smw_assets.dat` e o `zelda3_assets.dat` levam conteúdo do cartucho: são só para uso próprio.
Para trocar só o programa e manter os dados instalados, rode sem a ROM. A extração dos dados por este script ainda não foi testada com uma ROM
de verdade; os programas compilados foram, com os dados que já estavam no aparelho.

- **Salvamentos e opções:** `~/.local/share/smw`, `~/.local/share/sm` e `~/.local/share/zelda3`.
- **Opções do Zelda:** 16:9, troca de item no L e no R, abertura que pode ser pulada e correções de defeitos do original. Tudo está no
  `zelda3.ini`, com a explicação de cada uma.
- **Botões:** nas posições do controle do Super Nintendo (o A do Xbox é o B).

## Perfect Dark

O [port do Perfect Dark](https://github.com/perfect-dark-pc-port/perfect_dark) (MIT) roda a missão e o multijogador em tela dividida do cartucho.

```bash
build/build-perfectdark.sh --deploy                    # compilação cruzada (~30 s) e instala em /opt/btv9/perfectdark
```

A ROM **americana 1.1** (MD5 `e03b088b6ac9e0080440efed07c1e40f`) vai para o cartão, em `nativos/perfectdark/pd.ntsc-final.z64`.

- **Resolução:** o padrão é 720x480, que segura 60 quadros/s no começo da primeira missão. Em 1280x720 ficou entre 40 e 55. Para mudar, use
  `DefaultWidth` e `DefaultHeight` em `~/.local/share/perfectdark/pd.ini`, onde também ficam os botões e os salvamentos.
- **Patch** (`build/patches/jogos/perfectdark/perfectdark-gl21.patch`): o port pede GLSL 1.30 e a Mali-450 só tem o 1.20. O tamanho das
  texturas passa a ir para o shader por uniforme, e mipmaps e anisotropia só são pedidos quando ligados.

## Diablo e Hellfire

O [DevilutionX](https://github.com/diasurgical/DevilutionX) tem pacote ARM64 oficial, que roda no BTV9 sem compilar nada:

```bash
build/build-diablo.sh --deploy                         # baixa, confere e instala em /opt/btv9/devilutionx
```

Do **seu** CD ou da sua cópia digital, ponha em `nativos/diablo` o `DIABDAT.MPQ` e, para o Hellfire, o `hellfire.mpq`, o `hfmonk.mpq`, o
`hfmusic.mpq` e o `hfvoice.mpq`. Salvamentos e opções ficam em `~/.local/share/devilutionx`.

## WipEout

O [wipeout-rewrite](https://github.com/phoboslab/wipeout-rewrite) é uma reescrita do jogo de PlayStation. **O projeto não tem licença**, e o autor
diz que ele pode ter partido do código da versão de PC, que vazou em 2022. Por isso, aqui só há o endereço dele e os nossos ajustes, e o
programa compilado não deve ser distribuído.

```bash
build/build-wipeout.sh --deploy                        # compilação cruzada (segundos) e instala em /opt/btv9/wipeout
```

Os dados vão para `nativos/wipeout/wipeout` no cartão, com as pastas `common`, `textures`, `sound`, `music` e `track01` a `track15` do **seu** disco
americano. As músicas precisam estar em [QOA](https://github.com/phoboslab/qoa) (`music/track01.qoa`, `track02.qoa`...); sem elas, só falta a música.

- **Ajustes** (`build/patches/jogos/wipeout`): o projeto também pede modelos de menu da versão de PC e 11 músicas. Só com o disco de PlayStation,
  outros modelos entram no lugar e a lista para na última música que existir.
- **Direcional analógico:** nos menus funciona; na corrida, só o direcional digital vem ligado. Mude em `Options`, dentro do jogo.
- **Salvamentos e opções:** `~/.local/share/phoboslab/wipeout`.

## Tomb Raider (OpenLara)

O [OpenLara](https://github.com/XProger/OpenLara) (BSD) é um motor aberto dos Tomb Raider clássicos. Compile e instale com:

```bash
export BTV9_HOST=root@IP-DO-APARELHO
build/build-openlara.sh --deploy                       # compilação cruzada (menos de 1 min) e instala em /opt/btv9/openlara
```

Os dados saem da **sua** cópia do jogo e vão para o cartão, em `nativos/openlara`, com as pastas do disco:

- **PC:** a pasta `DATA` (o motor procura `DATA/GYM.PHD` no primeiro jogo, `data/ASSAULT.TR2` no segundo e `data/JUNGLE.TR2` no terceiro);
- **PS1:** as pastas do disco, com `PSXDATA/GYM.PSX` (primeiro jogo) ou `DATA/ASSAULT.PSX` / `DATA/JUNGLE.PSX` (segundo e terceiro);
- **música do primeiro jogo:** faixas do CD em `audio/track_02.ogg`, `audio/track_03.ogg`... Sem elas, só faltam as músicas.

Um jogo por pasta: para ter outro, use outra pasta e passe-a ao lançador no atalho
(`OpenLara 2 | /opt/btv9/nativos/OpenLara.sh /media/JOGOS/nativos/openlara2`). Salvamentos e opções ficam em `~/.openlara`.

O patch `build/patches/jogos/openlara/openlara-btv9.patch`:

- desenha cada parte do corpo dos personagens em separado: o índice de osso variável passa das 512 instruções da
  Mali-450, o shader não compila e o jogo ficava em 0,9 fps, sem a Lara;
- começa com iluminação média e sombras simples (60 fps). Em `Detail Levels`, sombras em `Medium` baixam para 30 fps e
  iluminação em `High` para 55–60. Ficam travadas a água acima de `Low` (o driver não desenha em textura de meia
  precisão) e as sombras em `High` (mais pesadas que `Medium`; não foram medidas);
- lê os gatilhos LT e RT do controle.

## Mario Party 1, 2 e 3 (Trinity)

O [mario-party-trinity-recomp](https://github.com/n64hub/mario-party-trinity-recomp) (GPL-3) recompila os três jogos num programa
só, em cima do Mario Party 3: os 20 tabuleiros e os minijogos dos três na mesma partida. O original pede Vulkan, que a Mali-450 não
tem. Aqui `build/mptrinity/` (também GPL-3) troca o vídeo e a tela inicial por uma camada em OpenGL ES 2, com o plugin glide64mk2
do mupen64plus. Compile e instale com:

```bash
export BTV9_HOST=root@IP-DO-APARELHO
build/build-mptrinity.sh PASTA-DAS-ROMS --deploy       # ~20 min na primeira vez, com ~3 GB de download; instala em /opt/btv9/mptrinity
```

`PASTA-DAS-ROMS` tem as **suas** três ROMs americanas em `.z64` (32 MB cada), com qualquer nome: o script as reconhece pelo conteúdo.
O código dos jogos sai delas, então o programa pronto é só para uso próprio; não distribua. O jogo também as lê ao rodar. No
cartão, elas ficam em `nativos/marioparty`, com estes nomes: `marioparty.us.z64`, `marioparty2.us.z64` e `marioparty3.us.z64`.
Depois, `sudo ./install.sh` para o lançador aparecer. No aparelho:

- **Controles:** cada controle ligado é um jogador, na ordem em que foi ligado. RB acelera o jogo enquanto apertado. Segurar o botão
  Xbox fecha.
- **Partidas e opções:** `~/.config/mptrinity`. Não há tela de opções: elas estão nos arquivos `.json` de lá.
- **Imagem:** 4:3, como no console, em 720p.
- **Medido:** 30 fps nos menus, em dois tabuleiros (um do Mario Party 1, outro do 2) e em sete minijogos dos três jogos. Cai para
  14–28 por instantes nas aberturas e trocas de cena. ~530 MB de memória, parte dela no swap comprimido; 68–77 °C; ~15 s para abrir.
  Os 14 tabuleiros do 1 e do 2 e os minijogos dos três foram conferidos por foto, num PC.
- **Não testado:** partida inteira até o fim, dois ou mais controles e jogo pela internet (desligado aqui).

Para testar sem ninguém no controle, `BTV9_ROTEIRO=arquivo` joga sozinho e vai direto a qualquer minijogo (comandos em
`build/mptrinity/src/teste.cpp`). `BTV9_STATS=1` escreve os fps e `BTV9_FOTOS=pasta,N` guarda uma foto a cada N quadros.

## Need for Speed Underground 2 (VitaU2)

O [VitaU2](https://github.com/badgerfromhell/VitaU2) (GPL-3) é um motor aberto, em Rust, que lê os arquivos do jogo de PC. Foi feito
para o PS Vita; aqui ele roda sobre uma camada própria (`build/vitau2/`, também GPL-3) que troca o sistema do Vita por OpenGL ES 2,
SDL2 e FreeType. É uma experiência: funciona, mas foi pouco jogado. Compile e instale com:

```bash
export BTV9_HOST=root@IP-DO-APARELHO
build/build-vitau2.sh --deploy                         # ~10 min na primeira vez; instala em /opt/btv9/nfsu2
build/build-vitau2.sh --mapas "PASTA-DO-JOGO"          # prepara os mapas em work/build/vitau2/NFSU2PORT (~1,4 GB)
```

`PASTA-DO-JOGO` é a **sua** cópia instalada no PC, na versão 1.2 (a que tem `TRACKS`, `CARS`, `GLOBAL`...). No cartão ficam duas pastas
(~3 GB), que o jogo procura sem diferenciar maiúsculas:

- `nativos/nfsu2/data/nfsu2`: os arquivos do jogo;
- `nativos/nfsu2/data/NFSU2PORT`: os mapas preparados. Os perfis salvos também vão para lá, em `save`.

Depois, `sudo ./install.sh` para o lançador aparecer. No aparelho:

- **Controles:** A acelera, X freia, Start pausa. Os gatilhos só funcionam trocando nas opções do jogo. Vale o primeiro controle ligado.
- **Resolução e trava:** 960x540 com 30 quadros/s nas corridas e na cidade, um a cada duas atualizações da TV; menus a 60. No
  lançador, `BTV9_RENDER=1280x720` e `BTV9_LOCK=0` mudam isso (em 720p a corrida fica em 26–30).
- **Medido:** circuito 29–30, cidade 30, drift 28–30, apresentação antes da corrida 26–28, garagem 40–47 (sem trava), ~320 MB de RAM.
  Numa sessão de 4,5 min em 720p, o processador ficou em 80–83 °C e perdeu velocidade; em 540p, 73 °C numa corrida curta.
- **Contador de fps:** saiu do canto; volta em `Status lines: Full`, nas opções.
- **Não testado:** terminar uma corrida, tela dividida, rede e uma volta longa pela cidade.

## GTA 2

O [port nativo](https://github.com/cdeletre/gta2-browser/tree/native-multiplayer) do
[gta2-browser](https://github.com/M1sterMo/gta2) (MIT) roda o motor da decompilação
[gta2_re](https://github.com/CriminalRETeam/gta2_re) com SDL2 e OpenGL ES 2, como nos consoles portáteis do PortMaster.
O jogo é o freeware que a Rockstar liberou em 2004.

```bash
build/build-gta2.sh --deploy                           # compila (~20 min) e instala em /opt/btv9/gta2
```

Os dados (411 MB) vão para o cartão, em `nativos/gta2/data`. Eles saem do instalador da Rockstar, com as ferramentas
do pacote (instaladas em `/opt/btv9/gta2/tools`):

```bash
curl -LO https://archive.org/download/gta2_rockstar-classics/GTA2INSTALLER.exe   # 346 MB, MD5 764848b25aed87b69da472f18c19580d
scp GTA2INSTALLER.exe root@IP:/media/JOGOS/nativos/gta2/
# no aparelho:
cd /media/JOGOS/nativos/gta2 && T=/opt/btv9/gta2/tools
LD_LIBRARY_PATH=$T $T/iss_extract x GTA2INSTALLER.exe data1.cab data1.hdr data2.cab
LD_LIBRARY_PATH=$T $T/unshield x data1.cab
mv App_Executables/data . && rm -rf App_Executables _* data1.cab data1.hdr data2.cab GTA2INSTALLER.exe
```

Depois rode o instalador de novo para o jogo aparecer no menu. Salvamentos e opções ficam em `~/.local/share/gta2`
(`conf/controls.ini` tem o mapa dos botões). Medido em Downtown: 30,3 ticks/s (a velocidade original), ~58 quadros/s
interpolados, 74% de um núcleo, 123 MB de RAM e 68 °C.

- **Botões:** o lançador força o padrão Xbox (`GTA2_FACE_BUTTONS=xbox`, A embaixo e B à direita). O resto segue a
  versão de PlayStation: R2 atira, R1 pula ou freia de mão, L1 e L2 trocam a arma. Dá para mudar em `conf/controls.ini`.
- **Sair:** Start, depois A duas vezes. Segurar o botão Xbox também fecha.

## Crash Bandicoot: The Wrath of Cortex (protótipo)

O [NuWorld](https://github.com/denzi-gh/crashwoc-nuworld) é um port nativo da versão de PS2. Ele pede OpenGL mais novo que
o da Mali-450; aqui roda com um renderizador OpenGL 2.1 feito para ela, que está no
[fork](https://github.com/victorgmbraga/crashwoc-nuworld-wasm).

```bash
build/build-nuworld.sh --deploy                        # compila e instala em /opt/btv9/nuworld
```

Os dados saem da **sua** ISO (testado com a PAL), com `NuWorld --import`, e ficam no cartão, em `nativos/nuworld/disc`.
Depois rode o instalador de novo para o jogo aparecer no menu. Opções (`settings.toml`) e salvamentos também ficam em
`nativos/nuworld`; o lançador copia as opções iniciais de `/opt/btv9/nuworld/settings.toml`.

- **Imagem:** 16:9 de verdade (campo de visão maior), desenhado em 640x360 e ampliado 2x com pixels nítidos.
  `aspect = "4:3"` alivia o aparelho.
- **Desempenho:** a velocidade do jogo se mantém em 98–100%. The Gauntlet fica em 57–60 fps; Jungle Rumble atualiza a tela a 60, mas o
  jogo gera 30 imagens novas por segundo; Crash and Burn fica em 34–37 fps.
- **Falta:** luzes do tipo spot, borrão e tremor de calor.
- **Sair:** no menu do jogo ou segurando o botão Xbox.

## re3

O re3 roda aqui com [ajustes para a Mali-450](../build/patches/jogos/re3/LEIA-ME.md)
(o LEIA-ME de lá também explica a versão exigida, as variáveis e o benchmark). Este repositório não traz nem baixa o re3:
você precisa já ter a pasta dele e a **sua** cópia da versão de PC do jogo.

```bash
build/build-mesa.sh --deploy                           # Mesa e SDL2 do BTV9: sem eles fica abaixo de 30 fps
build/build-sdl2.sh --deploy
build/build-re3.sh ~/caminho/re3 --deploy              # compila e instala em /opt/btv9/re3 (--rollback volta)
```

Copie a pasta do jogo para o cartão, em `nativos/re3`, e **por cima dela** os arquivos do re3 (textos, fontes e botões):

```bash
scp -r "/caminho/da/sua/copia/." root@IP:/media/JOGOS/nativos/re3/
scp -r ~/caminho/re3/gamefiles/. root@IP:/media/JOGOS/nativos/re3/
```

Depois rode o instalador de novo para o jogo aparecer no menu. As opções ficam em `nativos/re3/re3.ini` e os
salvamentos em `nativos/re3/userfiles`. O lançador desenha em 640x360, ampliado 2x pelo controlador de vídeo, e corrige
a zona morta dos analógicos quando ela está em 0 (o personagem andava sozinho). Segurar o botão Xbox fecha o jogo.

## reVC

Funciona como o [re3](#re3), com [ajustes próprios](../build/patches/jogos/revc/LEIA-ME.md): além do desempenho, um limite
de memória que evita travadas de vários segundos na troca de ilha. Você precisa já ter a pasta do reVC e a **sua** cópia da
versão de PC do jogo. O Mesa e o SDL2 do BTV9 são os mesmos do re3.

```bash
build/build-revc.sh ~/caminho/reVC --deploy            # compila e instala em /opt/btv9/revc (--rollback volta)
scp -r "/caminho/da/sua/copia/." root@IP:/media/JOGOS/nativos/revc/
scp -r ~/caminho/reVC/gamefiles/. root@IP:/media/JOGOS/nativos/revc/
```

Depois rode o instalador de novo para o jogo aparecer no menu. As opções ficam em `nativos/revc/reVC.ini` e os salvamentos
em `nativos/revc/userfiles`.
