# 8. TV e mídia (Kodi)

O sistema **TV e mídia** do EmulationStation abre o **Kodi 21** do Debian direto na tela (GBM + GLES 2, sem
ambiente gráfico), como os jogos. Para voltar aos jogos, use **Energia → Sair** no Kodi ou segure o botão
Xbox por 5 s.

O instalador já deixa:

- pacotes `kodi`, `kodi-inputstream-adaptive` (streaming com DASH/HLS e DRM) e `kodi-peripheral-joystick`;
- idioma **português do Brasil** (baixado do repositório oficial do Kodi) e região Brasil (relógio 24 h);
- tela inicial enxuta: **Add-ons** (os "apps"), **Vídeos** e **Favoritos**. Os outros itens voltam em
  Configurações → Interface → Skin → Configurar skin → Itens do menu principal;
- **CEC** (controle remoto da TV pelo HDMI) ligado, mas **sem desligar a TV** ao sair do Kodi
  (`~/.kodi/userdata/peripheral_data/cec_CEC_Adapter.xml`).

As configurações só são copiadas se ainda não existirem (`--reconfigurar` volta ao padrão). Com `--kodi-filmes`, ele
também instala a tela de filmes e séries descrita em [Filmes e séries](#filmes-e-séries-opcional).

### Tirar o Kodi

Para instalar o sistema sem ele, use `./install.sh --sem-kodi`. Para tirar um Kodi já instalado, rode no aparelho, como root
(a última linha apaga também as configurações, os complementos e as chaves guardadas no Kodi):

```bash
apt-mark manual python3-pycryptodome     # o YouTube também usa
apt-get purge --autoremove 'kodi*'       # confira a lista antes de aceitar
rm -rf /opt/btv9/kodi /opt/btv9/kodi.prev /opt/btv9/kodi-texto.py
rm -rf /home/SUA_CONTA/.kodi
```

## Kodi próprio (interface mais fluida e vídeo no decodificador)

`BTV9_HOST=root@IP build/build-kodi.sh --deploy` compila o Kodi 21.2 do Debian com ajustes para este aparelho e o instala
em `/opt/btv9/kodi`. O Kodi do Debian continua instalado: dele vêm a skin, os dados e os complementos binários. Na próxima
abertura, o `midia/Kodi.sh` usa o próprio se a versão do pacote do Debian for a mesma da compilação. Se não for, ou se ele
não carregar, abre o do Debian. Desfazer: `build/build-kodi.sh --rollback`.

Medido com a Arctic Fuse 2 em 1080p (quadros/s durante o movimento, pelo `drm_vblank_event_delivered`):

| | Kodi do Debian | Kodi próprio |
|---|---|---|
| Tela inicial, para os lados | 24–30 | 44 na primeira passada, 50–59 depois |
| Tela inicial, trocando de fileira | 24–30 | 35–54 (média 46) |
| Lista de filmes | 24–30 | 45–47 |
| Tela inicial parada | redesenha a 30/s, ~75% de um núcleo | não redesenha, ~10% de um núcleo |
| Conteúdo da tela inicial pronto | 45–50 s | ~18 s |
| Fechar | 23–40 s | 8–21 s |

O que muda (`build/patches/kodi-21.2-btv9.patch`):

- **condições da skin:** eram 75% da CPU de cada quadro. As animações seguem a cada quadro, mas as condições são
  reavaliadas a cada três, ou logo depois de um comando. As das capas se revezam (1/16 por quadro; a capa em foco segue a
  janela). Itens fora da tela quase não são processados nem desenhados;
- **capas que só andam:** a capa sem nada mudando por dentro tem só a posição e a transparência corrigidas, em vez de ser
  processada de novo;
- **fundo da tela:** as camadas grandes (fanart, degradês) são juntadas numa textura quando se repetem por dois quadros, e
  daí em diante viram um desenho só;
- **desenhos em lote:** imagens com a mesma textura e cor que não se sobrepõem vão juntas para a GPU;
- **degradês de tela cheia:** cada camada lia 8 MB por quadro na Mali-450. As que são só degradê são guardadas em 1/8 ou
  1/4 do tamanho, quando a ampliação refaz a mesma imagem;
- **ícone de "carregando":** anda ~15 vezes por segundo. A 60, redesenhava a tela toda e o uso da memória derrubava o Wi-Fi;
- **Python:** o Kodi pedia `PYTHONOPTIMIZE`, que os `.pyc` do Debian não atendem, e a biblioteca padrão era recompilada a
  cada script (3,1 s contra 0,8 s);
- **vídeo:** H.264 e VP9 de 8 bits vão para o decodificador do S905X e dele direto para um plano da tela, sem cópia, com
  legenda e controles por cima. Usa um `libavcodec` próprio (o patch do `build-mpv.sh`).

| Formato | Onde decodifica | Trocas de tela no prazo |
|---|---|---|
| H.264 1080p24 e 1080p60 | decodificador | 100% |
| VP9 720p30 | decodificador | 100% |
| HEVC 1080p24 | CPU (77–82 °C) | 89–100% |
| H.264 e HEVC de 10 bits | CPU | tempo real |

O HEVC fica na CPU porque o driver trava no fim do vídeo. O lançador liga `videoplayer.useprimedecoder` para o Kodi próprio
e desliga para o do Debian, que com essa opção não toca H.264.

## Desempenho do Kodi do Debian (1080p 30 qps)

Ele decodifica vídeo **na CPU**:

| Formato | CPU do Kodi (400% = 4 núcleos) | Temperatura |
|---|---|---|
| H.264 | ~180% | 71 °C |
| VP9 | ~160% | 71 °C |
| HEVC | ~280% | 76 °C |

Todos em tempo real. A interface do Kodi fica em 1080p, a mesma do menu. O Kodi ocupa ~200–250 MB de RAM.

## YouTube, Netflix e Prime Video

Não há apps oficiais para Linux; os complementos do Kodi fazem esse papel:

| Serviço | Complemento | Observação |
|---|---|---|
| YouTube | YouTube (repositório oficial do Kodi) | precisa de chaves de API próprias do Google (gratuitas) |
| Netflix | Netflix (repositório do CastagnaIT) | Widevine L3: normalmente até 720p |
| Prime Video | Amazon VOD (repositório do Sandmann79) | Widevine L3: normalmente SD a 720p |

O Widevine é instalado pelo **InputStream Helper** (≥ 0.8.6, que suporta ARM 64 bits; exige
`inputstream.adaptive` ≥ 20.3.5 — o Debian 13 traz o 21.5). Ele baixa o módulo do Google e pede que você aceite
a licença. Complementos não oficiais podem parar de funcionar quando o serviço muda algo.

## Filmes e séries (opcional)

`sudo ./install.sh --kodi-filmes` deixa o Kodi parecido com o Stremio: a tela inicial mostra fileiras de capas
(filmes e séries em alta, populares, nos cinemas...), cada título tem a sua página, e o Play abre a lista de fontes. O
app do Stremio não serve aqui: a versão para Linux (GTK 4 + WebKit) não cabe em 788 MB nem roda bem na Mali-450.

| Complemento | Papel |
|---|---|
| Arctic Fuse 2 (skin, repositório do jurialmunkey) | menu lateral Início, Filmes, Séries, Jacktook e Complementos. A Fuse 3 exige o Kodi 22 |
| TMDb Helper | catálogo, capas e sinopses do TMDb, em português. O Play chama o Jacktook |
| Jacktook | procura as fontes (complementos do Stremio ligados) e toca |

O instalador baixa, de cada um e das dependências, a versão mais nova que roda no Kodi 21 (~270 MB, uns 5 min pelo
Wi-Fi). Depois liga tudo no banco de complementos do Kodi (`files/scripts/kodi-filmes.py`) e troca a skin. Também
instala o repositório oficial do Kodi (`kodi-repository-kodi`, que o Kodi do Debian não traz) e os de cada autor, para
as atualizações. O banco só existe depois que o Kodi abre pela primeira vez: se ele nunca foi aberto, o instalador
avisa. Nesse caso, abra o Kodi, saia e rode de novo. Se o Kodi estiver aberto, o instalador fecha ele.

Ajustes para o BTV9 (`files/kodi-filmes`, copiados só se ainda não existirem):

- o menu lateral (`addon_data/script.skinvariables/nodes/skin.arctic.fuse.2/skinvariables-shortcut-sidemenu.json`);
- sem o desfoque das imagens, que pesa na GPU;
- sem o destaque no topo da tela inicial: ele vem da biblioteca, que fica vazia ("Sem Resultados");
- sem o assistente da primeira abertura;
- no teclado, sem o pedido para instalar o `plugin.program.autocompletion`;
- fundos guardados em 720p (`fanartres`), capas em 540p (`imageres`), splash desligado (`splash=false`) e redesenho sob demanda (`algorithmdirtyregions` 3 + `smartredraw` + `nofliptimeout` 0);
- `tmdbhelper.enablecrop` e `hub.home.enabledetailedinformation` desligados, e tela inicial com 2 widgets (`limit=10`) para reduzir threads Python e RAM;
- `videoplayer.useprimedecoder` fica por conta do `midia/Kodi.sh` (ver [Kodi próprio](#kodi-próprio-interface-mais-fluida-e-vídeo-no-decodificador)). O `videoscreen.limitguisize` só atua acima de 1080p em GBM.

### Fonte dos vídeos

O repositório não traz nenhuma fonte nem chave: a escolha e a configuração dos complementos ficam por sua conta.

Para não digitar textos longos no controle, abra o teclado no Kodi e mande o texto do PC, salvo num arquivo:
`ssh root@IP_DO_BTV9 /opt/btv9/kodi-texto.py < texto.txt`. Ele não aparece no terminal. Serve para qualquer teclado
aberto no Kodi, como o das chaves de API do YouTube.

### Desempenho com o Kodi do Debian (medido no BTV9)

- **Memória:** com a Fuse 2 e os complementos em Python, o Kodi passava de 750 MB e ia quase todo para o swap (1
  quadro/s). Com duas arenas do malloc (`MALLOC_ARENA_MAX=2` no `midia/Kodi.sh`, que vale para qualquer skin) e os fundos
  em 720p, fica em ~500 MB.
- **Navegação:** 28–30 quadros/s nas listas de filmes e 6–15 na tela inicial. A Arctic Horizon 2, testada como
  alternativa mais leve, fez ~14 quadros/s nas mesmas listas. Parada, a Fuse 2 gasta 15–20% de cada núcleo.
- **Vídeo:** H.264 1080p toca na CPU, mas o processador chega a 87–90 °C e baixa o clock para 0,67–1,2 GHz. HEVC pesa
  mais.
- **Rede:** pelo Wi-Fi de 2,4 GHz, o aparelho baixou ~390 KB/s (~3 Mbit/s). Um filme 1080p de
  3,1 Mbit/s em média não acompanhou o tempo real. Use o cabo de rede e prefira arquivos menores (até uns 2 GB por
  filme) e sem 60 quadros/s.

### Desfazer

- Voltar à skin padrão: **Configurações → Interface → Skin → Estuary**. Os complementos continuam instalados.
- Cópias do estado anterior (com o Kodi fechado): `~/.kodi/userdata/guisettings.xml.antes-filmes` e
  `~/.kodi/userdata/Database/Addons33.db.antes-filmes`.

## YouTube sem o Kodi (Loveseat)

O sistema **TV e mídia** também abre, como **YouTube**, o [Loveseat](https://github.com/victorgmbraga/Loveseat) (antes CatTubeLite), fork do
[CatTube](https://github.com/coderastic/CatTube) (Rust, licença MIT) para aparelhos fracos, um app de YouTube para TV.
Compile e instale o app com `BTV9_HOST=root@IP build/build-cattube.sh --deploy` e o player dele com
`BTV9_HOST=root@IP build/build-mpv.sh --deploy`. Sem o app, o instalador não mostra a entrada no menu. Na primeira abertura, o app baixa o `yt-dlp` e o Deno para `~/.local/share/cattube`
(~90 MB) e mantém o `yt-dlp` atualizado.

O nome e o logotipo do YouTube no app e no menu são só desta instalação: o logotipo é de outra empresa e não vai para o
repositório. Coloque-os em `local/cattube/` (`nome.txt`, `logo.png` e `menu.png`, ver `build/build-cattube.sh`) antes de
compilar. Sem eles, o app compila com o nome e a marca do CatTube.

- **Tela:** o app só abre em Wayland ou X11, então `midia/YouTube.sh` usa o compositor `cage` com o `seatd` e força
  1920x1080 (sem isso, a TV vai para 4K). O app desenha numa tela de 1280x720 ampliada 1,5x.
- **Vídeo:** H.264 até 1080p60, com o decodificador do S905X. O FFmpeg do Debian copia cada quadro para a RAM e o mpv
  redesenha a tela pela GPU, que não passa de 30 quadros/s em 1080p. O `build-mpv.sh` compila um `libavcodec` e um mpv
  0.40 próprios, em `/opt/btv9/mpv`, só para este app: o quadro vai do decodificador para o compositor sem cópia
  (`hwdec=v4l2m2m` + `vo=dmabuf-wayland`, `cattube-mpv/direto/mpv.conf`). Medido com um arquivo 1080p60: 59,8 trocas de
  tela por segundo, também com os controles abertos. Sem esse player, o `YouTube.sh` volta para o mpv do Debian, que
  descarta um quadro sim, outro não (`cattube-mpv/mpv.conf`). Desfazer: `build/build-mpv.sh --rollback`.
- **1080p60 só pelo cabo:** decodificar 1080p a 60 quadros/s derruba o Wi-Fi do aparelho (2,4 GHz). Com o vídeo vindo de
  um arquivo local, um download pelo Wi-Fi cai de ~1000 para ~100 KB/s e o ping do roteador passa de 700 ms; uma cópia
  contínua de memória faz o mesmo sem vídeo nenhum. Clock menor no decodificador e plano de vídeo dedicado não
  mudaram nada. Por isso o `YouTube.sh` confere a rede ao abrir: pelo cabo, 1080p60; pelo Wi-Fi, vídeos de 60 quadros/s
  em 720p60 e os demais em 1080p (`CATTUBE_AVC60_HEIGHT=720`), juntando 6 s de vídeo quando a rede não acompanha.
- **Compilação e memória:** o `build-cattube.sh` compila com `CATTUBE_MAX_HEIGHT=1080`, `CATTUBE_CODECS=avc,vp9` e
  `CATTUBE_AVC60_HEIGHT=1080`: o app não oferece nem toca nada acima disso nem AV1. O `install.sh` instala o `quickjs`
  (`qjs`), usado no lugar do Deno (**2,3 MB** de RAM contra ~80–120 MB), e o `YouTube.sh` cria o padrão com `buffer=32`
  e sobe o `cattube-watchdog.py` sob demanda.
- **Tela preta ao abrir:** o driver do decodificador (`meson-vdec`) tem uma corrida. Quando o aviso de formato do vídeo
  chega entre a reserva dos quadros e o início da captura, ele não religa o decodificador e o vídeo fica sem imagem.
  Medido em uma transmissão ao vivo: 16 de 24 aberturas sem imagem. `build/build-meson-vdec.sh --deploy` compila o
  módulo corrigido (`build/patches/meson-vdec-corrida-src-change.patch`) e o instala em `updates/`, sem apagar o
  original. Depois disso, 24 de 24 aberturas deram imagem. O H.264 que trava no FFmpeg acima pode ser a mesma falha.
- **HEVC que trava depois de um salto (29/12/2026):** o número de ordem do quadro (POC) pode ser negativo depois de um salto, ou desde
  o início em alguns vídeos. O driver o comparava sem sinal: esses quadros nunca saíam, prendiam os buffers, e o decodificador
  parava. Além disso, a passagem pelo zero soltava quadros fora de ordem. Corrigido em
  `build/patches/meson-vdec-hevc-poc-negativo.patch`, que o mesmo script aplica. No caso que travava, 0 de 200 quadros viraram
  200, idênticos aos da CPU, também com vídeo que já começa com POC negativo. O HEVC ainda perde os últimos quadros do vídeo
  (até 7 de 1440).
- **Controles:** setas, OK e Voltar do remoto ou de um teclado. O app não lê controle de jogo: enquanto ele está
  aberto, o `padteclas.py` (uinput) faz o controle mandar as mesmas teclas do remoto, no app e no player:

  | Controle | Tecla | No app | No player |
  |---|---|---|---|
  | direcional / analógico esquerdo | setas | navegar (segurar repete) | ←/→ voltam/avançam 10 s; ↑ controles; ↓ vídeos relacionados |
  | A | Enter | OK; segurar 0,6 s abre as opções do vídeo | mostra os controles; de novo, pausa |
  | B | Esc | voltar | fecha o vídeo |
  | X | Backspace | apaga uma letra na busca (fora dela, volta) | fecha o vídeo |
  | Y | F2 | opções do vídeo (reproduzir, ir para o canal) | — |
  | LB / RB | Rewind / Forward | — | −30 s / +30 s |
  | LT / RT | Previous / Next | — | −90 s / +90 s |

  Para fechar o app: Voltar na tela inicial dele, o botão Xbox segurado (5 s; Home do 8BitDo: 1,5 s) ou o Home do
  remoto segurado 3 s.
- **Avançar 10 s às vezes não anda:** o player faz seeks por keyframe, e dentro do trecho já baixado o mpv pode voltar
  ao keyframe anterior ao destino (medido: um +10 s ficou no lugar e o seguinte andou 12 s). Vale para a seta → do
  remoto e do controle; os saltos de 30 e 90 s e os recuos funcionam.
- **Falha ocasional:** o YouTube às vezes recusa o endereço do vídeo (HTTP 403). Abrir o vídeo de novo costuma resolver. O app mostra
  o motivo na tela e, se a falha foi ao trocar a qualidade, recarrega o vídeo uma vez, do mesmo ponto.
