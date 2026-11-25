# 5. Jogos nativos

O sistema **Jogos nativos** lista os lançadores de `/opt/btv9/nativos`. O instalador só deixa os que estão
instalados; depois de instalar algo novo, rode `sudo ./install.sh` outra vez.

| Jogo | Programa | Dados | Desempenho no BTV9 |
|---|---|---|---|
| Doom / Doom II | dsda-doom (software 640x400) | Freedoom (Debian, BSD) em `doom/` | 60 fps |
| Quake | núcleo TyrQuake (software 320x200) | LibreQuake 0.09 (BSD), baixado | ~54 fps |
| Cave Story | núcleo NXEngine | freeware (Pixel), baixado | 60 fps |
| Beneath a Steel Sky, Flight of the Amazon Queen, Drascula, Lure of the Temptress | ScummVM | pacotes do Debian (gratuitos) | ok |
| OpenTTD | OpenTTD (SDL software, 1280x720) | OpenGFX/OpenSFX/OpenMSX (Debian) | ok; controle vira mouse |
| **Super Mario 64** | sm64ex (OpenGL 2.1) | **seu cartucho** | 30 fps |
| **Banjo-Kazooie** | Lighthouse (renderizador adaptado para OpenGL 2.1) | **seu cartucho** | 30 fps em 640x360 |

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

Saves e opções ficam em `~/.local/share/sm64ex`. O patch `build/patches/sm64ex-btv9.patch`:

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
vez como o usuário dos jogos (com o ES parado):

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
