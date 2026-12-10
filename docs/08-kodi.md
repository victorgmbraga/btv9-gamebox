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

## Desempenho (medido no BTV9, 1080p 30 qps)

O Kodi do Debian decodifica vídeo **na CPU** (o decodificador do S905X, `meson_vdec`, não é usado por ele):

| Formato | CPU do Kodi (400% = 4 núcleos) | Temperatura |
|---|---|---|
| H.264 | ~180% | 71 °C |
| VP9 | ~160% | 71 °C |
| HEVC | ~280% | 76 °C |

Todos em tempo real. A interface do Kodi fica em 1080p, a mesma do menu. O Kodi ocupa ~200–250 MB de RAM.
Com o FFmpeg do Debian, o decodificador do aparelho funciona para VP9 (`vp9_v4l2m2m`, ~290 qps) mas **trava** em
H.264 e HEVC.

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
- decodificação por software (`videoplayer.useprimedecoder = false`, padrão): no FFmpeg 7.1 do Debian 13, os decodificadores `*_v4l2m2m` não expõem `hw_config` `AV_PIX_FMT_DRM_PRIME` (só cópia), então ligar `useprimedecoder` no Kodi 21 do Debian quebra a reprodução H.264 (`CDVDVideoCodecDRMPRIME::AddData - Invalid data found`). O `videoscreen.limitguisize` também só atua acima de 1080p em GBM (em tela 1080p a GUI continua 1920×1080).

### Fonte dos vídeos

O repositório não traz nenhuma fonte nem chave. Os complementos não oficiais e as fontes de torrent ficam por sua conta.
Com uma conta de debrid (TorBox, Real-Debrid etc.), o Torrentio funciona como no Stremio:

1. Monte o endereço em `torrentio.strem.fun/configure`, ou use este com a sua chave da TorBox no lugar de `CHAVE`.
   Ele pede a melhor qualidade que cabe, sem 4K, HDR, remux nem gravação de cinema, e põe os dublados primeiro:

   ```
   https://torrentio.strem.fun/sort=qualitysize|qualityfilter=4k,brremux,hdrall,dolbyvision,dolbyvisionwithhdr,threed,cam,scr|language=portuguese|debridoptions=nodownloadlinks,nocatalog|torbox=CHAVE/manifest.json
   ```

2. No Kodi, abra as configurações do Jacktook e vá em **Pesquisar → Stremio: Gerenciamento de complementos →
   Adicionar Addon Personalizado**. O teclado aparece.
3. Em vez de digitar no controle, mande o endereço do PC, com ele salvo num arquivo:
   `ssh root@IP_DO_BTV9 /opt/btv9/kodi-texto.py < torrentio.txt`. O texto não aparece no terminal. O
   `kodi-texto.py` serve para qualquer teclado aberto no Kodi, como o das chaves de API do YouTube.

### Desempenho (medido no BTV9)

- **Memória:** com a Fuse 2 e os complementos em Python, o Kodi passava de 750 MB e ia quase todo para o swap (1
  quadro/s). Com duas arenas do malloc (`MALLOC_ARENA_MAX=2` no `midia/Kodi.sh`, que vale para qualquer skin) e os fundos
  em 720p, fica em ~500 MB.
- **Navegação:** 28–30 quadros/s nas listas de filmes e 6–15 na tela inicial. A Arctic Horizon 2, testada como
  alternativa mais leve, fez ~14 quadros/s nas mesmas listas. Parada, a Fuse 2 gasta 15–20% de cada núcleo.
- **Vídeo:** H.264 1080p toca na CPU, mas o processador chega a 87–90 °C e baixa o clock para 0,67–1,2 GHz. HEVC pesa
  mais.
- **Rede:** pelo Wi-Fi de 2,4 GHz, o aparelho baixou ~390 KB/s (~3 Mbit/s) da TorBox e da Cloudflare. Um filme 1080p de
  3,1 Mbit/s em média não acompanhou o tempo real. Use o cabo de rede e prefira arquivos menores (até uns 2 GB por
  filme) e sem 60 quadros/s.

### Desfazer

- Voltar à skin padrão: **Configurações → Interface → Skin → Estuary**. Os complementos continuam instalados.
- Cópias do estado anterior (com o Kodi fechado): `~/.kodi/userdata/guisettings.xml.antes-filmes` e
  `~/.kodi/userdata/Database/Addons33.db.antes-filmes`.

## YouTube sem o Kodi (CatTubeLite)

O sistema **TV e mídia** também abre, como **YouTube**, o [CatTubeLite](https://github.com/victorgmbraga/CatTubeLite), fork do
[CatTube](https://github.com/coderastic/CatTube) (Rust, licença MIT) para aparelhos fracos, um app de YouTube para TV. Compile e instale com `BTV9_HOST=root@IP build/build-cattube.sh --deploy`. Sem isso, o instalador
não mostra a entrada no menu. Na primeira abertura, o app baixa o `yt-dlp` e o Deno para `~/.local/share/cattube`
(~90 MB) e mantém o `yt-dlp` atualizado.

O nome e o logotipo do YouTube no app e no menu são só desta instalação: o logotipo é de outra empresa e não vai para o
repositório. Coloque-os em `local/cattube/` (`nome.txt`, `logo.png` e `menu.png`, ver `build/build-cattube.sh`) antes de
compilar. Sem eles, o app compila com o nome e a marca do CatTube.

- **Tela:** o app só abre em Wayland ou X11, então `midia/YouTube.sh` usa o compositor `cage` com o `seatd` e força
  1920x1080 (sem isso, a TV vai para 4K). O app desenha numa tela de 1280x720 ampliada 1,5x.
- **Vídeo:** H.264 até 1080p, com o decodificador do S905X (`/opt/btv9/cattube-mpv/mpv.conf`). VP9 em 4K, o padrão do
  app, não acompanha. O `install.sh` instala o `quickjs` (`qjs`), que o CatTubeLite usa no lugar do Deno (**2,3 MB**
  RSS medidos no BTV9 contra ~80–120 MB do Deno), e o `YouTube.sh` cria o padrão com `buffer=32` e sobe o
  `cattube-watchdog.py` sob demanda. Com o Mesa enxuto (`/opt/btv9/mesa`), `mpv + cage` caíram de **166,3 MB** para
  **121,5 MB** de RAM (−44,8 MB). O `vo=dmabuf-wayland` + `hwdec=v4l2m2m` (zero-copy) foi testado e descartado: o
  FFmpeg 7.1 do Debian 13 só expõe `v4l2m2m-copy` (sem `AV_PIX_FMT_DRM_PRIME`). Com a tela em 1080p, a GPU só dá conta de até 30 quadros/s: nos vídeos de 60 quadros/s, um
  perfil do `mpv.conf` descarta um quadro sim, outro não, logo depois do decodificador, e o vídeo segue na mesma
  resolução a 30 quadros/s. Medido em 720p60: 268 quadros perdidos em 12 s sem o perfil e nenhum em regime permanente com ele. Em 1080p, mesmo
  a 30 quadros/s, perde ~12–13% dos quadros; na prática ficou aceitável, e o app abre em 1080p. Em 720p não perde nenhum. O
  `build-cattube.sh` compila com `CATTUBE_MAX_HEIGHT=1080` e `CATTUBE_CODECS=avc,vp9`: o app não oferece nem toca nada
  acima disso nem AV1.
- **Tela preta ao abrir:** o driver do decodificador (`meson-vdec`) tem uma corrida. Quando o aviso de formato do vídeo
  chega entre a reserva dos quadros e o início da captura, ele não religa o decodificador e o vídeo fica sem imagem.
  Medido em uma transmissão ao vivo: 16 de 24 aberturas sem imagem. `build/build-meson-vdec.sh --deploy` compila o
  módulo corrigido (`build/patches/meson-vdec-corrida-src-change.patch`) e o instala em `updates/`, sem apagar o
  original. Depois disso, 24 de 24 aberturas deram imagem. O H.264 que trava no FFmpeg acima pode ser a mesma falha.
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
- **Falha ocasional:** o YouTube às vezes recusa o endereço do vídeo (HTTP 403). Abrir o vídeo de novo costuma resolver.
