# Histórico do projeto

Como a instalação chegou ao que está neste repositório, o que foi tentado e o que deu errado. Serve para quem
for mexer no projeto entender o porquê de cada escolha. O passo a passo para instalar está nos outros guias.

## Aparelho e restrições

- BTV9/B9: Amlogic S905X (placa p212), GPU Mali-450 (driver `lima`, só **OpenGL ES 2.0 / OpenGL 2.1**),
  1 GB de RAM (~790 MB utilizáveis), eMMC de 16 GB, sem Bluetooth funcionando.
- Armbian do ophub, Debian 13 (trixie) ARM64, Mesa 25, SDL2 2.32, saída por DRM/KMS (sem X11 nem Wayland).
- Regras seguidas do começo ao fim:
  - não modificar Device Tree, u-boot nem GPIO;
  - só pacotes compatíveis com o Debian 13;
  - priorizar desempenho e pouca memória.

## 2026-11-07 — Sistema base

- **Interface**: o ES-DE provavelmente exige GLES 3 (não confirmado); a Mali-450 só tem GLES 2. Por isso foi
  escolhido o **EmulationStation do RetroPie**, compilado com `-DUSE_MESA_GLES=On` (renderizador GLES 2.0).
  Roda direto em KMS (`SDL_VIDEODRIVER=kmsdrm`) com ~100 MB de RAM.
- **Imagem fantasma**: com o ES aberto, a tela mostrava a imagem de baixo misturada. A causa é que o ES
  escrevia alfa < 255 no framebuffer ARGB (`AR24`), e o OSD do Amlogic usa esse alfa para misturar camadas.
  A correção foi `glBlendFuncSeparate(..., GL_ZERO, GL_ONE)` no `Renderer_GLES20.cpp`, que mantém o alfa da
  tela. A mesma causa apareceu depois nos jogos nativos (ver 2026-11-09).
- **Serviço** `emulationstation.service`: substitui o login no tty1 (`Conflicts=getty@tty1`). O
  `es-stoppost.sh` só devolve o login se o ES saiu pelo menu, não num `restart`/`reboot`.
- **RetroArch 1.20** do Debian em KMS/GL, com os núcleos do apt: Nestopia, Snes9x, Genesis Plus GX, Gambatte
  e mGBA.
- **Atalhos**: tentar usar o botão Compartilhar como tecla de atalho ficou confuso. A solução final:
  - o botão **Xbox sozinho** abre o menu do RetroArch, sem tecla modificadora;
  - **segurar o Xbox 5 s** fecha qualquer jogo. Quem faz isso é o `xbox-hold-exit.py`, que lê `BTN_MODE`
    direto do evdev e só usa a biblioteca padrão do Python.
- **Português**: o ES ganhou um dicionário (`PtBr.h`) aplicado só na hora de desenhar o texto. Os valores
  internos e as configurações continuam em inglês, então nada quebra. No RetroArch: `user_language = "7"`.
- **Kernel**: foi atualizado de 6.12.103 para 6.12.116, porque o 6.12.103 às vezes travava ao reiniciar.
  - O `armbian-update` testa a rede por `http://github.com`; a porta 80 dava timeout, e foi preciso usar
    https.
  - Depois disso os pacotes `*-ophub` ficam em `hold`, e o `armbian-update` não é mais usado, para não
    mexer no Device Tree.
- **eMMC**: antes, a memória inteira foi copiada para o PC (o comando está em docs/01). Depois veio o
  `armbian-install -m no -a no`, modelo 109, ext4.
  - O bootloader de fábrica ficou idêntico (conferido byte a byte).
  - A ordem de boot continua SD → USB → eMMC, então um cartão de recuperação sempre funciona.
  - O boot pela eMMC leva ~25 s.
- **Cartão de jogos**: o SD de 64 GB foi formatado em exFAT com o rótulo `JOGOS` e montado em
  `/media/JOGOS`.
  - Na `/etc/fstab` ele tem `nofail`; o serviço do ES espera o cartão montar, mas sobe mesmo sem ele.
  - Saves e estados salvos ficam na eMMC.
  - O exFAT não tem links simbólicos: os arquivos são copiados de verdade.
- **Limpeza de serviços**: Bluetooth (o chip BCM43362 não responde: timeout -110), rpcbind, NFS e vnstat
  foram desligados.
- **Controle**: o Xbox Series por USB às vezes desconectava (*disconnect* no `dmesg`). Isso aponta para o
  cabo ou a energia da porta USB; um hub com fonte resolve.

## 2026-11-08 — Fork do EmulationStation e acabamento

- **Compilar no PC**: compilar no aparelho era lento e enchia a eMMC de pacotes `-dev`. Tudo passou para um
  contêiner Docker Debian 13 ARM64 no PC (são os scripts de `build/`). No aparelho ficaram só as
  bibliotecas de execução.
- **Fork** [victorgmbraga/emulation-station-btv9](https://github.com/victorgmbraga/emulation-station-btv9), branch
  `btv9`, com estas mudanças:
  - correção do alfa e tradução para o português;
  - remoção do que pesa ou não é usado: scraper, vídeo/VLC, protetores de tela além de escurecer/apagar,
    temas que não sejam o minui e visões de lista que não sejam a básica;
  - **modo pixel**: tudo é desenhado em 640x360 e ampliado 2x (sem suavização) para 1280x720;
  - fonte Press Start 2P (tamanhos múltiplos de 8);
  - ícones, molduras e interruptores em pixel art, gerados pelos scripts de `tools/`;
  - menus enxutos: as opções sem sentido nesta caixa ficaram fixas em `Settings::applyFixed()`;
  - menu **WI-FI** (lista redes, teclado na tela, esquece redes), que chama o `wifi.sh` via sudo; a senha
    passa pela entrada padrão, nunca pela linha de comando;
  - menu **PROCURAR ATUALIZAÇÕES**: o GitHub Actions do fork compila cada tag `btv9-*` e publica o release.
    No aparelho, o `es-update.sh`:
    - baixa e confere o release pelo timer diário ou pelo menu;
    - instala no próximo início do ES;
    - volta sozinho para a versão anterior se a nova cair 2 vezes no primeiro minuto (isso foi testado);
    - também atualiza os pacotes do Debian, num serviço separado, para que o apt termine mesmo se o ES
      reiniciar.
- **Tema minui**: reescrito para o formato do ES do RetroPie, a partir do design do MinUI e do tema
  minui-menu-es-de. Ficou só com retângulos de cor sólida e a fonte livre.
- **Abertura e 720p**:
  - Imagem de abertura pelo Plymouth (tema `btv`). Sem `plymouth.ignore-serial-consoles`, o Plymouth cai em
    modo texto, porque existe `console=ttyAML0`.
  - O ES assume a tela com `plymouth quit --retain-splash`, sem piscar o console.
  - `video=HDMI-A-1:1280x720@60e` na linha do kernel deixa o console, o ES e o RetroArch todos em 720p.
- **Segurança**:
  - ES e RetroArch rodam como uma conta comum, não como root;
  - o sudo libera só comandos específicos (desligar, Wi-Fi, atualização);
  - o SSH do root só aceita chave;
  - o LLMNR foi desligado;
  - a conta saiu dos grupos `disk`, `docker` e `dialout`.
- **Volume**: a saída HDMI não tem controle de volume em hardware. O `/etc/asound.conf` cria um volume por
  software ("Master"), usado pelo ES e pelo RetroArch.
- **Menos escrita na eMMC**:
  - o log fica só na RAM (journald `volatile`, 16 MB, rsyslog desligado);
  - as tarefas diárias do apt e do man-db rodam 40 min depois de ligar, com prioridade mínima.
  - O efeito colateral: o log de um travamento se perde ao reiniciar.
- **RetroArch**:
  - menu RGUI com as cores do tema e a mesma fonte;
  - Menu Rápido só com o essencial;
  - o analógico esquerdo funciona como direcional quando o núcleo não usa analógico;
  - PlayStation com remap posicional e analógico forçado como direcional.
- **Pasta de núcleos**: a `libretro_directory` é `~/.config/retroarch/cores`, com links para os núcleos.
  O RetroArch só associa o `.info` de um núcleo que está nessa pasta; sem isso, ele escondia "Arquivos de
  salvamento" nos núcleos compilados.
- **Controles**: o adaptador 8BitDo (modo XInput) entrega os botões por posição, como num controle Xbox.
  O RetroArch usa layout posicional nos dois controles.
- **Mais sistemas**: Sega CD, PC Engine/CD, Atari 2600 e MAME 2003. Detalhes:
  - o `ra.sh` troca para o MAME 2003-Plus os romsets listados em `mame2003plus.txt`;
  - o Genesis Plus GX compilado (o do Debian não lê CHD) vale também para Mega Drive e Master System.
- **Desempenho medido** (RetroArch `--max-frames`):
  - quase tudo a 60 fps;
  - alguns jogos de fliperama da Midway a 53–56 fps;
  - Tekken 3 a ~30 fps; Tekken 1 e 2 travam no núcleo.

## 2026-11-08/09 — Jogos nativos

- **ScummVM** (pacotes do Debian): Beneath a Steel Sky, Flight of the Amazon Queen, Drascula e Lure of the
  Temptress, abertos direto, sem a tela de jogos do ScummVM.
- **Quake**:
  - O QuakeSpasm (OpenGL) dava 8 fps em 720p e 20 fps em 360p. Foi trocado pelo núcleo **TyrQuake**
    (software, 320x200, ~54 fps).
  - O `colormap.lmp` do LibreQuake tem 16384 bytes e o TyrQuake exige 16385. O `quake-colormap.py` cria um
    `pak2.pak` corrigido.
- **Wolfenstein 3D**:
  - núcleo ECWolf **fixo no commit `cdba5cd`**: o código de ago/2026 quebra os menus;
  - precisa do `ecwolf.pk3` (um zip de `wadsrc/static`);
  - o remap troca A/B para atirar e usar.
- **OpenTTD**: renderização por software, em pt-BR. Enquanto o jogo está aberto, o `padmouse.py` (uinput)
  transforma o controle em mouse.
- **SuperTux**: cai no renderizador SDL, sem GL, e fica a 60 fps.
- **SuperTuxKart**: com a configuração padrão, faltava memória. Ficou jogável com os gráficos no mínimo
  (texturas de 128 px, sem luz dinâmica); usa ~360 MB.
- **Fantasma nos jogos nativos**: RetroArch, SuperTux e OpenTTD não tinham o problema (o RetroArch usa
  `XR24`, sem alfa). Para SuperTuxKart, ScummVM e Banjo-Kazooie foi criado o `btv9-opaque.so`:
  - ele é carregado com `LD_PRELOAD`, intercepta `SDL_GL_SwapWindow` e limpa só o alfa antes de cada
    quadro;
  - o ScummVM precisa de `--gfx-mode=opengl`, senão usa o SDL_Renderer e o gancho não pega.
- **Super Mario 64** (sm64ex `d7ca2c0`, alvo GLES2):
  - compilado a partir do dump do cartucho do dono;
  - roda a 30 fps estáveis, com ~31% de CPU e 88 MB de RAM;
  - para o fantasma, foi usado `glColorMask` sem alfa depois do `glClear`.
- **Banjo-Kazooie** (Lighthouse `9ad3b27`):
  - os shaders foram adaptados para GLSL 1.20 (OpenGL 2.1);
  - é obrigatório compilar com `-mcpu=cortex-a53`: o padrão `-mcpu=native` gera instruções que o S905X não
    tem (SIGILL);
  - o `bk.o2r` precisa ser gerado pelo próprio jogo no aparelho; o gerado no PC travava ao carregar as
    texturas da interface;
  - um tar feito no macOS levou arquivos `._*`, que quebram o extrator (use `COPYFILE_DISABLE=1`);
  - em resolução interna 0,5 (640x360) faz ~38 fps; em 1,0 faz 12 fps, limitado pela GPU.

## 2026-11-09/11 — Repositório público

- Os scripts foram reescritos sem nenhum dado do aparelho (o endereço vem de `BTV9_HOST`).
- Do tema saíram a fonte comercial e o som do tema de referência; ficou só o que é próprio ou tem licença
  livre.
- Configurações copiadas do aparelho para `files/`:
  - a conta do usuário virou marcador (`@USER@`, `@HOME@`);
  - senha, rede Wi-Fi, chaves e IPs ficaram de fora.
- `install.sh`: tudo isso numa instalação repetível. Os núcleos que o Debian não tem vêm do buildbot do
  libretro, para não redistribuir binários.
- Testes do instalador:
  - os arquivos gerados conferem com o aparelho em uso;
  - a lista de pacotes e a primeira instalação do ES foram testadas num contêiner Debian 13 ARM64;
  - **ainda falta testar num BTV9 de fábrica**.
- Antes de publicar: o histórico foi refeito num commit novo, com e-mail noreply, e o
  `tools/check-publico.sh` passou a procurar segredos e ROMs no histórico.

## 2026-11-12 — Preto acinzentado, som e desempenho do Banjo-Kazooie e do Super Mario 64

- **Preto acinzentado** numa TV OLED:
  - a captura do framebuffer tinha preto puro e alfa 255, então não era o problema do alfa;
  - a EDID da TV tem 4 blocos (HF-EEODB). O bloco 2 chegava corrompido pelo DDC do HDMI e o kernel 6.12 descartava
    a EDID inteira. Sem EDID: modo DVI, 1280x720 CVT (74,44 MHz) em vez do CEA (74,25 MHz) e sem AVI InfoFrame;
  - correção: EDID da TV em arquivo, só os blocos 0 e 1 sem o HF-EEODB (`files/scripts/edid-tv.py`), com
    `drm.edid_firmware=` no `APPEND`. Device Tree e u-boot continuam sem mudança;
  - a substituição pelo debugfs (`edid_override`) só vale depois de uma releitura do conector. O `modetest` não
    provoca releitura enquanto o ES é o dono da tela; escrever `detect` e depois `on` em
    `/sys/class/drm/card0-HDMI-A-1/status` provoca;
  - ler a EDID com `i2ctransfer` em blocos de 128 bytes dava dados embaralhados; byte a byte com `i2cget` funciona.
- **Som do Banjo-Kazooie**: o HDMI recusa taxas abaixo de 32 kHz (`IEC958 ... -22`), e o driver não passa essa
  restrição ao ALSA, nem com a EDID certa. O `asound.conf` agora converte tudo para 48 kHz (o RetroArch já usava
  48 kHz, então ele não ganha conversão).
- **Banjo-Kazooie**:
  - texturas tremendo e em blocos: o filtro "three-point" do Lighthouse faz contas de coordenada no shader, que
    na Mali-450 são de 16 bits (`fract(texCoord*texSize)` com valores na casa das centenas só tem precisão de
    0,25). Com o filtro linear a GPU amostra direto da coordenada; resolveu e ficou bem mais rápido;
  - com sincronia vertical, o Lighthouse interpola para 60 fps por padrão. A linha principal usava 85% de um
    núcleo, a caixa chegava a 80 °C e o kernel limitava a CPU a 1,0–1,2 GHz. Com `InterpolationFPS = 30`
    e MSAA 4x: 72% de um núcleo, 71 °C e CPU sem limite; a GPU segue no máximo (744 MHz);
  - o driver (Mesa 25, OpenGL 2.1) tem `EXT_framebuffer_multisample` e `EXT_framebuffer_blit`, então o MSAA do
    jogo funciona.
- **Super Mario 64**: em algumas áreas caía para ~20 fps com o som picotando. A CPU sobrava (27% de um núcleo)
  e a GPU estava no máximo; o filtro "three-point" (`texture_filtering 2`) lê 3 vezes cada textura a 1280x720.
  Com o linear, o contador do Mesa (`GALLIUM_HUD` gravando em arquivo, `GALLIUM_HUD_VISIBLE=false`) mostrou
  30 fps estáveis (mediana 30,0; 5% pior 29,9). Desenhar a 640x360 com `fullscreen false` não serve: o SDL
  (kmsdrm) troca o modo da TV para 640x480 a 67 Hz, a imagem estica e a faixa de cor sai errada. 640x360 e MSAA
  ficam para um patch que desenhe numa imagem fora da tela, como o Lighthouse faz.
- Depois dessas mudanças, um `systemctl reboot` não voltou e foi preciso tirar da tomada (ver docs/07, "Reinício
  trava às vezes").

## 2026-11-17 — TV e mídia (Kodi)

- Interfaces oficiais de TV (apps da Netflix e do Prime para TVs, YouTube no Cobalt) só existem para aparelhos
  licenciados ou exigiriam compilar e adaptar muito; o Android (Waydroid) não cabe em 788 MB nem na Mali-450.
  Navegador desenha na CPU e não usa o decodificador de vídeo. Escolhido o **Kodi** do Debian.
- Kodi 21 do Debian já vem com GBM e GLES: abre direto na tela, 720p60, sem imagem fantasma (não precisa do
  `btv9-opaque.so`), áudio pelo `asound.conf`, CEC reconhecido (`/dev/cec0`).
- Decodificação só por software (`ff-h264`, `ff-vp9`, `ff-hevc`), mas 1080p30 roda em tempo real. Testando o
  `meson_vdec` com o FFmpeg (`*_v4l2m2m`): VP9 ok, H.264 e HEVC travam o processo (só sai com `kill -9`).
- O CEC do Kodi, por padrão, desliga a TV ao sair; como sair do Kodi é voltar aos jogos, isso foi desligado.
  Com o CEC ligado, o Kodi também copia o idioma do menu da TV (que estava em pt-PT): desligado.

## 2026-11-12/18 — Controle remoto original

- O controle 2.4 GHz não é USB nem Bluetooth: um módulo Beken BK2451 na placa injeta IR NEC (endereço
  `0x4040`) na linha do receptor `meson-ir`. A linha tem pulsos espúrios de 60–300 µs; os decodificadores do
  kernel perdiam ~2/3 dos apertos e geravam códigos `imon` falsos.
- Solução: `nec-remote` (Python + `python3-evdev`) lê o lirc bruto, filtra pulsos < 200 µs, decodifica NEC e
  cria o teclado virtual `nec-2g4-remote`. 28 teclas mapeadas e testadas com `evtest` em 2026-11-18.
- Power: `HandlePowerKey=ignore` e `HandlePowerKeyLongPress=poweroff` no logind, para um toque acidental não
  desligar o aparelho.
- 2026-11-20: o controle não funcionava no EmulationStation. O ES abria o `nec-2g4-remote` e recebia as teclas,
  mas o fork (como o original) só usa o teclado se houver uma entrada `Keyboard` no `es_input.cfg`; o
  `loadDefaultKBConfig()` nunca é chamado. Entrada acrescentada (setas, OK, Voltar, Menu). Testado
  injetando eventos no `/dev/input/event3` e comparando capturas, e no controle de verdade.
- Até 2026-11-19 a única cópia estava no aparelho; foi para o repositório (o mapa de 28 teclas foi refeito a
  partir da tabela testada, e a unidade ganhou `ConditionPathExists=/dev/lirc0`).

## 2026-11-19/20 — Super Mario 64 em 640x360 com MSAA e interface nítida

- Sem perder os 30 fps, o patch passou a desenhar o 3D numa imagem fora da tela de 640x360 com MSAA 4x e ampliar
  2x para a TV, como no Lighthouse. Alvo trocado de GLES2 (`TARGET_RPI`) para OpenGL 2.1 de desktop: no GLES2 do
  lima o `GL_EXT_multisampled_render_to_texture` aceita 4 amostras mas não resolve. Junto: alpha-to-coverage nas
  texturas recortadas e mipmaps.
- Em 640x360 o placar e a fonte (320x240 no N64, filtro "point") ficavam com 1,5 pixel por pixel original:
  pixels de tamanhos desiguais e letras com traços quebrados. Correção: um marcador (`gDPNoOpTag`) em
  `render_game()` logo depois da cena 3D; ao encontrá-lo, o renderizador resolve o MSAA, amplia a cena para a
  tela e desenha o resto em 1280x720. Cada pixel do N64 vira 3x3. Medido: 29,8–30,1 fps.
- Tentado e descartado: ampliar as texturas da interface com Scale2x e filtro linear. Fica suave demais e
  destoa do jogo; o desejado são pixels nítidos e uniformes. (No caminho: a fonte do placar e a dos diálogos já
  entram no cache de texturas na tela de escolha de arquivo.)
- O primeiro marcador ficou dentro de `#ifdef TARGET_PC`, que não existe no sm64ex: o compilador o descartou e
  duas rodadas de teste foram em vão. Uma linha no log mostrou o problema.
- O `sm64config.txt` do aparelho está com `texture_filtering 0` (pixels nítidos também no 3D).
- Goombas com uma faixa clara no corpo: o corpo usa a textura do rosto em modo "clamp" (estica a borda marrom), e
  nos mipmaps menores a borda se mistura com o branco dos olhos. Mipmaps agora só nas texturas repetidas (chão,
  grades); as "clamp" (rostos, decalques) ficam sem, como no jogo original.
- Mario sumia de uma vez no teletransporte (antigo, não veio do MSAA): o efeito usa o "alpha dither" do N64, que o
  sm64ex imita com `fract(sin(x) * 143758.5453)`; na precisão de 16 bits da Mali-450 isso estoura e dá sempre 0.
  Trocado por dither ordenado (Bayer 4x4) só com números pequenos: cada pixel aparece ou não conforme o alfa.

## 2026-11-20 — Telas dos jogos e arte dos consoles no EmulationStation

- Pedido: arte à direita da lista. Escolhas: captura da jogabilidade (pixel art nativa, combina com o modo
  pixel), arte dos consoles em pixel art própria, imagens no cartão.
- Fork do ES: a lista básica ganhou uma imagem `md_image` (o fork tinha tirado imagens, vídeos e as visões
  detalhada/grade). Caminho por convenção, `<pasta da ROM>/media/<nome>.png`: sem scraper nem metadados, vale
  também nas coleções. Escala inteira (ou 1/n) e posição em pixel inteiro; carregamento síncrono para saber o
  tamanho na hora (as telas têm poucos KB).
- `thumbnails.libretro.com` estava vazio (404); os repositórios `libretro-thumbnails` do GitHub funcionam.
  `/opt/btv9/baixar-telas.py` lista `Named_Snaps` pela API de árvores do Git (2 chamadas por sistema; o limite
  sem login é 60/h) e baixa pelo `raw.githubusercontent.com`. Resultado: 1.943 de 1.996 jogos com tela
  (arcade, MAME e PlayStation 100%).
- Arte dos sistemas: `tools/pixel-consoles.py` desenha 22 artes 128x96 com formas planas (sem logotipos);
  o tema as mostra em 2x à direita, por `${system.theme}`.
- Ajuste pedido em seguida: fonte das listas de 16 para 8 px (a Press Start 2P só fica nítida em múltiplos de
  8 na grade de 640x360) e barra de seleção com cantos arredondados em degraus de pixel, em PNG no tamanho
  exato (320x20 e 280x20, `tools/pixel-selecao.py`): um SVG arredondado sairia suavizado. Lista de sistemas
  com 9 itens; linhas de 20 px (`lineSpacing` 2,5 e barra 5 px acima, `selectorOffsetY` -0,013889).

## 2026-11-20 — Nintendo 64 (mupen64plus)

- Pedido: o emulador de N64 mais leve, mesmo pouco preciso. A Mali-450 só tem GLES 2.0 / GL 2.1: fora o
  GLideN64 e o Mupen64Plus-Next (GLES 3), o ParaLLEl (Vulkan) e o Angrylion (software, lento na A53).
  Escolhido o mupen64plus 2.6.0 standalone com recompilador dinâmico ARM64, vídeo Rice em GLES2 e RSP em HLE
  (a receita do RetroPie no Raspberry Pi 3). O Debian 13 não tem pacotes: `build/build-mupen64plus.sh`.
- O core 2.6.0 exige Vulkan por padrão: `VULKAN=0`. Bibliotecas de execução: `libminizip1t64` e
  `libspeexdsp1` (no instalador).
- O ui-console não abre `.zip`: o `n64.sh` extrai a ROM para `/tmp` e apaga ao sair (sem `exec`, para o
  `trap` rodar mesmo quando o botão Xbox fecha o jogo).
- O Rice esticava o 4:3 na TV 16:9 e não tem opção de proporção; pedir 960x720 faria o SDL trocar o modo da
  TV. Patch (`patches/mupen64plus-video-rice-btv9.patch`): a tela vira 960x720 para o Rice, `glViewport`,
  `glScissor` e `glReadPixels` somam 160 px e as faixas são limpas de preto antes de cada troca de quadro.
- Super Mario 64 (zip do usuário): abre pelo ES, controle Xbox reconhecido sozinho (com vibração), cerca de
  77% de um núcleo na tela de título.
- Ao testar pelo controle remoto simulado: com a proteção de tela ("escurecer") ativa, o primeiro aperto só
  acorda a tela.

## 2026-11-20 — Padrão Xbox nos menus

- Pedido: padrão Xbox em vez do Nintendo. No ES, o controle 8BitDo ("Xbox 360 pad") estava desde 8/11 com
  confirmar no botão da direita; voltou para A=0, B=1, X=2, Y=3 (o Xbox Series já estava assim). No RetroArch,
  `menu_swap_ok_cancel_buttons = "true"`: A (baixo) confirma no menu. Dentro dos jogos ficou o mapeamento por
  posição (escolha do usuário).

## 2026-11-21 — Sprites dos consoles

- A arte própria dos sistemas foi trocada pelos sprites do pacote "2D Arcade & Consoles Sprites - 93 Pack"
  (Polyy.AI, itch.io, CC0). Cada objeto vem em folhas de 8x4 quadros (rotação), em 48/64/96 px, luz "studio"
  ou "sun" e 4 paletas; usado o quadro 2 (vista 3/4), 96 px, "16-bit", "studio", mostrado em 2x (192x192).
- O link de download do itch.io só vale na sessão do navegador que o gerou; o pacote gratuito baixa por
  `POST /download_url` → `POST /file/<upload>?source=game_download` sem chave.
- Master System: o console preto (`console_black_slim_vertical`) sumia no fundo preto; ficou um controle.
  "TV e mídia" não tem objeto no pacote: TV desenhada no `tools/consoles-sprites.py`.
- Em seguida, os ícones passaram a girar: o `console.png` é a folha inteira (8x4, 30 quadros) e o fork do ES
  ganhou `frameGrid`/`frameCount`/`frameRate` na imagem do tema (só as coordenadas de textura mudam) e o
  `update()` das imagens extras do sistema selecionado. 12 quadros/s, uma volta a cada 2,5 s.
  Um ES sem esse suporte não reconhece as propriedades novas: o tema e o release do fork andam juntos.
- A TV desenhada saiu: "TV e mídia" usa os 30 quadros do GIF da TV portátil do "3D Retro Tech Pack" (Polyy.AI,
  CC0), reduzidos a 96 px com paleta única de 32 cores. A TV de madeira sumia de costas no fundo preto.
- Revisão dos ícones: PlayStation passou ao console cinza e Doom ao computador retrô do pacote 3D (ambos trocados depois). Master System,
  PC Engine, PC Engine CD e Sega CD ainda mostram aparelhos de outros sistemas: nenhum dos pacotes tem esses consoles.
- Ícones padronizados no controle de cada console. Sega e PC Engine não têm controle no pacote: usam o mais parecido,
  recolorido. Portáteis, fliperamas (gabinete), TV e coleções continuam como o próprio objeto; Doom usa o monitor CRT.

## 2026-11-21 — Atualização manual do kernel

- `kernel-update.sh` instala o kernel do ophub ao lado do atual e muda só `LINUX`/`INITRD` no `uEnv.txt`; a volta é
  restaurar esse arquivo. Fora do `dpkg` e sem o `armbian-update`, que apaga o kernel anterior.
- O initramfs sai do `mkinitramfs` direto: o `update-initramfs` chama o hook `99-uboot`, que sobrescreve `/boot/uInitrd`.
- Testado com o 6.12.118 numa pasta de boot falsa (preparar, instalar, recusas, voltar, limpar) e depois no aparelho,
  onde ficou em uso. Iniciou e passou no `verify`, mas um dos reboots não voltou e foi preciso religar na tomada. O log
  dessa sessão se perdeu (fica na RAM), então a causa não foi confirmada. A volta ao 6.12.116 continua disponível.

## 2026-11-21 — CatTube

- App de YouTube para TV em Rust (egui), compilado de forma cruzada no PC. Roda no `cage`, porque não tem saída KMS,
  com OpenGL ES 2 na Mali-450. O `cage` abria em 4K: `wlr-randr` volta para 720p antes de abrir o app.
- O padrão (VP9 em 4K) travava. Com H.264 720p30 e `hwdec=v4l2m2m-copy`, reproduziu sem perder quadros.
- Patch: Deno ARM64, preferência por até 30 quadros/s e `GO_BACK`, o nome da tecla Voltar no mpv.

## 2026-11-21 — Jogos removidos

- SuperTux, SuperTuxKart e Wolfenstein 3D saíram do aparelho e do instalador, junto com o núcleo ECWolf.

## 2026-12-05 — Interface em 1080p

- **Menu**: `--resolution 1920 1080` no serviço do ES. O modo pixel continua desenhando em 640x360 e passa a ampliar
  3x, sem suavização, então a pixel art não muda.
- **Jogos em 720p**: a linha do kernel continua em `video=HDMI-A-1:1280x720@60e`. Ao abrir um jogo, o ES fecha o SDL,
  e o SDL devolve o modo do console (720p): os jogos ficam idênticos, no visual e no fps. Em troca, a TV troca de modo
  ao entrar e ao sair de cada jogo. A outra opção, tudo em 1080p, faria os jogos desenharem 2,25x mais pixels e tiraria
  os 240p do RetroArch da escala 3x exata.
- **1080p de PC**: o SDL abria o menu num 1920x1080 com sincronia negativa. Era o modo DMT 0x52 da VESA, que o kernel
  gera a partir do timing padrão `d1 c0` da EDID e lista antes do 1080p CEA (VIC 16). O SDL e o Kodi guardam só o
  primeiro modo de cada tamanho e frequência. O `edid-tv.py` passou a tirar esse timing quando a TV declara o VIC 16;
  testado antes pelo `edid_override` do debugfs.
- **YouTube (CatTube)**: em 1080p. O app desenha numa tela de 1280x720 e amplia 1,5x, sem mudança no código. O mpv
  perdia quadros em 1080p: 12% num 1080p30 e um terço num 720p60, contra zero em 720p, com o mesmo vídeo. O gargalo
  é a GPU desenhando a tela inteira duas vezes por quadro (mpv e `cage`), e o `gpu-dumb-mode` não ajudou. A saída foi
  um perfil condicional no `mpv.conf` (`vf=fps=30` quando `container-fps` > 31), mais a qualidade do app em 720p. Um
  limite de quadros por segundo dentro do CatTube faria os vídeos de 60 quadros/s tocarem em 480p, porque o YouTube
  só tem 30 quadros/s até 480p nesses vídeos.
- **Kodi**: já estava em 1080p (`videoscreen.screenmode`). Agora usa o 1080p CEA, como o menu.

## 2026-12-05/06 — Kodi com cara de Stremio

- O Stremio para Linux (Flathub, aarch64) usa GTK 4 e WebKit: não cabe em 788 MB nem roda bem na Mali-450. A
  alternativa foi Arctic Fuse 2 + TMDb Helper + Jacktook. A Fuse 3 exige o
  Kodi 22.
- **Memória**: com a Fuse 2 e os complementos em Python, o Kodi passou de 750 MB, foi quase todo para o swap e caiu
  para 1 quadro/s. O glibc cria até 8 arenas do malloc por núcleo, e cada complemento em Python roda numa thread própria, que pode
  ganhar uma arena.
  `MALLOC_ARENA_MAX=2` no `Kodi.sh` e `fanartres` 720 baixaram para ~500 MB e 6–19 quadros/s.
- **Skins**: nas mesmas listas de filmes, a Fuse 2 fez 28–30 quadros/s e a Arctic Horizon 2, 14. Ficou a Fuse 2, sem o
  desfoque e sem o destaque da tela inicial (que vinha da biblioteca vazia).
- **Reprodução**: H.264 1080p na CPU, com o SoC a 87–90 °C e clock entre 0,67 e 1,2 GHz. O gargalo foi o Wi-Fi de
  2,4 GHz, com ~390 KB/s.
- **Instalador** (`--kodi-filmes`): o Kodi registra como desligado todo complemento que aparece na pasta sem ter
  sido instalado por ele (`SyncInstalled`). Por isso o script liga cada um na tabela `installed` do `Addons33.db`, com a origem
  (repositório), e só depois que o Kodi abriu uma vez e criou o banco. Testado num perfil novo, com `HOME` separado.
- No teste, o Kodi caía (segfault) ~6 s depois de abrir, com qualquer skin. `PYTHONFAULTHANDLER=1` mostrou o serviço
  do TMDb Helper lendo uma configuração (`getSettingBool`): o `settings.xml` dele tinha um comentário XML. Sem o
  comentário, abriu.

## 2026-12-10 — Otimização geral de desempenho (boot, idle, RAM, GPU, mídia e emuladores)

- **Boot, memória e Wi-Fi:** removidos serviços ociosos do Armbian (`armbian-hardware-monitor`, `armbian-ramlog`,
  `armbian-zram-config` permaneceu para o swap com `lz4` e `zswap.enabled=0` no kernel para evitar compressão dupla),
  `systemd-udev-settle` saiu das dependências do ES/daemons, `99-btv9-perf.conf` (`page-cluster=0`, `swappiness=100`,
  `watermark_boost_factor=0`, `watermark_scale_factor=125`) e `wifi.powersave = 2` no NetworkManager. Boot caiu de
  **19,43 s** (13,58 s userspace) para **12,61 s** (7,33 s userspace).
- **Daemons em C e watchdog sob demanda:** `btv9-hold-exit.c` (`inotify` + `poll(-1)`) e `nec-remote.c` substituíram
  os equivalentes em Python; `cattube-watchdog.py` saiu de serviço fixo para rodar só dentro do `YouTube.sh`, e o
  `wifi-watchdog.sh` passou a checar `/sys/class/net/$IF/operstate` antes de chamar `nmcli`. RAM dos 3 daemons caiu de
  **41,9 MB** para **~2,6–5 MB** (hold-exit 1,1 MB, nec-remote 1,3 MB).
- **Mali-450, XR24 e Mesa/SDL2 dedicados:**
  - `btv9-opaque.so` reescrito para trocar `AR24 → XR24` (e `AB24 → XB24`) uma única vez no `ioctl(DRM_IOCTL_MODE_ADDFB2)`,
    zerando o passe `glClear` por quadro.
  - `build/build-mesa.sh` compila Mesa 25.0.7 só com `lima` + Wayland + OpenGL 2.1/GLES 2 (sem LLVM/swrast/Vulkan) em
    `/opt/btv9/mesa`, carregado por `gpu-env.sh`. Em `mpv + cage`, economizou **44,8 MB** de RAM (166,3 → 121,5 MB) e
    reduziu o ES de **127,8 MB** para **~45–80 MB**.
  - `build/build-sdl2.sh` compila SDL2 2.32.4 com scaler KMS (`BTV9_KMS_HEIGHT=480` no N64 quando instalado).
- **EmulationStation parado (idle):** patch `emulationstation-btv9-idle.patch` ativa `PowerSaverMode=enhanced` (0 fps
  na lista estática / `dim`, 12 fps no carrossel), `SDL_GL_DEPTH_SIZE=0` e corrige bug upstream em `PowerSaver.cpp`
  (`mWakeupTimeout > 0 && mWakeupTimeout < mMode`, que desligava o PowerSaver ao entrar na proteção de tela `dim`).
  GPU em repouso caiu de **744 MHz** para **125 MHz**, temperatura de **75 °C** para **58–64 °C** e load de ~1,5 para
  ~0,39.
- **Emuladores e compilação `-mcpu=cortex-a53`:** `-mcpu=cortex-a53` nos builds de ES, núcleos (`pcsx_rearmed`,
  `tyrquake`), GTA 2 e daemons C; `audio_resampler="cc"`, `video_threaded="true"` por núcleo (PS1, MAME, Quake),
  `gpu_thread_rendering="async"` + `spu_thread="enabled"` no PCSX-ReARMed, e 16 bits / interpolação leve no FBNeo.
- **Kodi e CatTubeLite (testados no aparelho):**
  - Kodi 21: `fanartres=720`, `imageres=540`, `splash=false`, `algorithmdirtyregions=3`, `smartredraw=true`, RSS off e
    Home da Fuse 2 reduzida a 2 widgets (`limit=10`). Testado `videoplayer.useprimedecoder=true` + `useprimerenderer=0`
    e **descartado**: o FFmpeg 7.1 do Debian 13 tem `hw_configs: []` em `*_v4l2m2m` (sem `AV_PIX_FMT_DRM_PRIME`), o que
    faz o `CDVDVideoCodecDRMPRIME` falhar com `-1094995529`. Com `useprimedecoder=false`, H.264 1080p30 tocou em tempo
    real (imagem confirmada por `kmsgrab`) e fechou limpo em 15 s. `videoscreen.limitguisize=1` não altera a GUI 1080p
    em GBM e foi retirado.
  - CatTubeLite: `quickjs` (`/usr/bin/qjs`) foi selecionado automaticamente pelo modo `tight_memory` (**2,3 MB** RSS em
    vez de ~80–120 MB do Deno), `buffer=32`, `CATTUBE_CODECS=avc,vp9`, e 720p60 manteve **0 quadros perdidos** em
    regime permanente com `btv9-30fps`. Testado `vo=dmabuf-wayland` + `hwdec=v4l2m2m` (zero-copy) e **descartado** pelo
    mesmo limite do FFmpeg 7.1 do Debian (`mpv --hwdec=help` só expõe `v4l2m2m-copy`).

## 2026-12-22 — re3 e patches por jogo

- Os patches do re3, que ficavam num repositório separado (`btv9-re3`), vieram para `build/patches/jogos/re3/`, com
  `build/build-re3.sh` e o lançador `re3.sh`. O lançador passou a usar o Mesa e o SDL2 comuns (`gpu-env.sh`) em vez
  das cópias em `/opt/btv9/re3/mesa` e `/opt/btv9/re3/sdl2`: os patches são os mesmos.
- Os patches do Super Mario 64 e do Banjo-Kazooie também foram para `build/patches/jogos/`.
- Depois, os patches do re3 foram refeitos para levar o mínimo do código original: a parte do librw (MIT) virou
  `build/patches/librw-mali450.patch`, a lógica foi para arquivos próprios e no re3 ficaram só chamadas, num patch sem
  contexto. O `build-re3.sh` deixou de baixar o re3 e passou a exigir a pasta do usuário, conferida por SHA-256.

## 2026-12-24 — YouTube: Loveseat, 1080p60 e o limite do Wi-Fi

- O CatTubeLite passou a se chamar **Loveseat**. Player próprio (`build/build-mpv.sh`): `libavcodec` 7.1 com saída DRM PRIME
  (patch do LibreELEC adaptado) e mpv 0.40 com `vo=dmabuf-wayland` corrigido. Arquivo 1080p60 a 59,8 trocas de tela/s.
- **Abertura lenta ocasional:** às vezes o YouTube entrega uma URL que ele mesmo recusa (403), e o app caía no `yt-dlp`, que
  levou mais de 90 s. Agora o app pede de novo como visitante novo: 6 de 6 vídeos abriram em 2,3–3,1 s.
- **Wi-Fi:** o 1080p60 pela rede parava para carregar, mas não por causa da internet: a decodificação derruba o Wi-Fi. A
  taxa por quadros/s decodificados (sem tela): 15 → 868 KB/s, 30 → 534, 45 ou mais → ~0–100. O eMMC, no mesmo barramento,
  não perde velocidade; o que cai é a taxa do rádio, o que sugere ruído elétrico da RAM em 2,4 GHz (não comprovado).
- Descartados com medição: tela 1080p parada, imagem de ruído, clock do decodificador de 667 a 250 MHz e plano de
  vídeo dedicado. A saída da TV em 720p ajuda (~505 contra ~259 KB/s com 720p60), mas a interface fica em 1080p.

## 2026-12-24 — Menu "vitrine", no estilo de uma TV box

- Pedido: algo como Google TV/Apple TV, minimalista. Entre três maquetes, foi escolhida a que mostra o item em foco na
  tela inteira, com uma fileira de apps e últimos jogos; letra lisa (Figtree, SIL OFL 1.1).
- Fork do ES (`es-app/src/views/vitrine/`): tela inicial, grade de jogos com os consoles em abas (LB/RB, ou subir até
  elas) e carregador de imagens em outra linha de execução. Opção `Interface` (`vitrine` ou `classica`), também no
  menu Interface > Estilo TV box. A vitrine desenha em 1920x1080, sem o modo pixel.
- Fundo ampliado em escala inteira pela GPU; cartões reduzidos por média de área, para os pixels ficarem uniformes. O
  escurecimento vai na cor dos vértices, no mesmo desenho do fundo: uma camada de tela cheia em vez de duas.
- Medido pelo `drm_vblank_event_delivered`: 60 fps na tela inicial, nas abas e rolando 7 s sem parar, com 1 quadro
  perdido em cerca de 2.000. Parado: 0 fps na grade e 1 fps na tela inicial (relógio). ES com 56 a 59 MB de RAM
  navegando, 77 MB depois de abrir e fechar um app.
- `es-stoppost.sh`: abria o login do console também quando o ES saía com erro, o que cancelava o `Restart=on-failure`.
  Agora o ES volta sozinho depois de uma queda ou do "reiniciar" do menu (que passou a sair com código 75).
- `Font::wrapText` nunca terminava (e consumia memória) com uma letra mais larga que a caixa; corrigido no fork.
- Históricos salvos a cada jogo (`SaveGamelistsMode=always`): os "últimos jogos" sobrevivem a uma queda de energia.

## Lições

- Medir trocas de tela não prova que o vídeo anda: o ícone de carregamento também dá 60/s. Confira a posição do vídeo.

- Qualquer imagem fantasma ou "tela lavada" neste aparelho é alfa < 255 no framebuffer: confira primeiro o
  alfa (captura com `ffmpeg -f kmsgrab`, formato `bgra`).
- Mali-450: OpenGL 2.1/GLES 2 apenas. Renderização por software costuma ganhar de GL em jogos 3D antigos
  (Quake).
- Não compile no aparelho: a memória acaba e a eMMC enche. Use um contêiner ARM64 com o mesmo Debian.
- Fixe os commits de projetos que mudam rápido (ECWolf, sm64ex, Lighthouse): o mais novo nem sempre funciona.
- O log na RAM economiza a eMMC, mas some ao reiniciar: para investigar um travamento, ative
  temporariamente `Storage=persistent`.
- "Tela lavada" com alfa 255 no framebuffer: confira a EDID (`/sys/class/drm/card0-HDMI-A-1/edid` com 0 bytes = TV
  tratada como monitor DVI, sem aviso de faixa de cor).
- O HDMI do S905X aceita qualquer taxa de áudio no ALSA mas falha abaixo de 32 kHz: mantenha uma taxa fixa no `plug`.
- Mali-450: evite contas com coordenadas de textura no fragment shader (precisão de 16 bits); prefira a amostragem
  direta da GPU. Vale para qualquer número grande no fragment shader (máx. 65504): ruído com `sin() * 43758`
  e afins dá lixo.
- Para medir fps de verdade num jogo OpenGL: `GALLIUM_HUD=fps,frametime GALLIUM_HUD_VISIBLE=false
  GALLIUM_HUD_DUMP_DIR=/tmp/hud` no lançador; nada aparece na tela e os valores ficam em arquivo.
- Mudança no renderizador: confirme pelo log que o código novo roda (uma linha na 1ª vez) antes de julgar pela
  tela. Comparar capturas pixel a pixel (`kmsgrab` + diferença) também evita conclusões erradas a olho.
- Kodi: arquivos de configuração parciais (`guisettings.xml`, `peripheral_data/*.xml`) bastam; ele completa o
  resto. Edite com o Kodi fechado (ele grava tudo ao sair) e feche-o pelo JSON-RPC (`Application.Quit`), não com
  `kill`, para ele salvar as configurações.
- Kodi 21: nada de comentário XML no `settings.xml` de um complemento em Python (`addon_data/plugin.*`): o Kodi cai
  quando o complemento lê uma configuração. O da skin aceita comentário.
- Kodi caindo sem rastro (o relatório pede o gdb): rode com `PYTHONFAULTHANDLER=1` para ver se foi código Python.

## 2026-12-24 — Atualização geral, limpeza e menu parado

- **Menu parado:** gastava ~17% de um núcleo com a tela escurecida. Em KMS/DRM, o `SDL_WaitEventTimeout` da SDL2 consulta
  os dispositivos a cada 1 ms. O fork do ES passou a consultar a cada 10 ms em repouso: ~1,8% de um núcleo.
- **Pacotes do Debian** atualizados. O `armbian-plymouth-theme` ficou em `hold`: ele roda o `update-initramfs`, que
  sobrescreve `/boot/uInitrd`, a cópia de volta do kernel.
- **Núcleos:** FBNeo (nightly de 24/12), PCSX-ReARMed `e18c574`, Genesis Plus GX `51348f6`, Beetle PCE Fast `2e08e70` e
  Stella `faf628f`, com a mesma velocidade dos anteriores. Não mudaram: MAME 2003 (só arquivos de apoio), MAME 2003-Plus
  (código instável naqueles dias), TyrQuake (sem atalho no aparelho) e ECWolf (fixo).
- **`apt autoremove`:** o Lighthouse usa a `libsdl2-net-2.0-0`, que sai junto com o ScummVM. As bibliotecas dos programas
  de `/opt` foram marcadas como instaladas à mão.
- **Descartado com medição:** pasta de `.info` do RetroArch só com os núcleos usados (~30 ms ao abrir) e
  `rate_limit_us` do `schedutil` de 300 para 4000 (sem diferença nos jogos).

## 2026-12-24 — Kodi liso

- Com a Arctic Fuse 2, o Kodi do Debian ficava em 24–30 quadros/s: ~29 ms de CPU por quadro (75% reavaliando condições da
  skin) e 18,2 ms de GPU. Parado, redesenhava a 30/s, e esse uso de memória derrubava o Wi-Fi do aparelho.
- **Kodi próprio** (`build/build-kodi.sh`), da mesma versão do Debian, que fica de reserva. Números e mudanças em
  [08-kodi.md](08-kodi.md).
- **Limites que ficaram:** trocar de fileira na tela inicial ainda perdia quadros (~30/s; ver 25/12), e o HEVC segue na CPU porque
  o driver trava no fim do vídeo.
- **Descartado com medição:** interface em 900p ampliada pela saída de vídeo (ganho de 2 a 4 quadros/s, com perda de nitidez).
- **Medição:** com o Kodi do Debian aberto, o SSH pelo Wi-Fi pode parecer travado. O aparelho segue funcionando: rode os
  testes soltos (`systemd-run`), gravando em arquivo.

## 2026-12-25 — Kodi: troca de fileira

- Medido alternando a versão de 24/12 com a nova, três vezes cada, no mesmo roteiro: a troca de fileira foi de 33 para 46
  quadros/s em média (de 28–38 para 35–54) e o movimento para os lados, de 49 para 57. CPU por quadro na troca de
  fileira: de ~24 para ~16 ms; GPU: de 16,5 para 14 ms. Mudanças em [08-kodi.md](08-kodi.md).
- Capturas das duas versões comparadas pixel a pixel (início, menu de contexto, ajustes, lista, controles do vídeo): só
  arredondamento, até 4 em 255.
- **Limites que ficaram:** cada tecla ainda custa um quadro de 25 a 38 ms (a troca de foco), e a fileira cai para ~30/s
  enquanto a memória está cheia (depois de vários vídeos seguidos, com ~120 MB no swap).

## 2026-12-25 — O que limita a velocidade, e reVC

- **Kernel e configurações não rendem mais nada nos jogos.** No re3 (4 cenas, 32 s), a base deu 34,6 e 33,5 quadros/s; o
  governador `performance` da CPU, 33,7; as interrupções em outro núcleo, 33,8; `transparent_hugepage=always`, 33,5. O jogo
  passa só ~15% do tempo no kernel, e o driver da Mali quase não muda do 6.12 para o 6.18.
- **Clock real:** os 1512 MHz pedidos são ~1,41 GHz, em 1 a 4 núcleos, por decisão do firmware da Amlogic. A 80 °C a CPU
  cai para 1200 MHz: um dissipador melhor segura o desempenho em partidas longas.
- **Cartão ou memória interna:** o cartão lê a ~23 MB/s e a memória interna, a ~100. No reVC isso só encurta a abertura
  (13,6 para 9,1 s); os engasgos não mudam.
- **reVC** entrou no repositório (`build/patches/jogos/revc/`, `build/build-revc.sh` e o lançador `reVC.sh`), no formato do
  re3. As travadas de vários segundos na troca de ilha eram falta de RAM: o jogo reservava metade da memória livre. Com o
  limite fixo de 40 MB, foram de 9–18 s somados para ~1 s, e a média, de ~27 para 29,5 quadros/s. Números no
  [LEIA-ME](../build/patches/jogos/revc/LEIA-ME.md).
- **O re3 não precisa do limite:** reserva até 290 MB, mas só usa 55, mesmo depois de 9 km na mesma ilha.
- **Não repetir:** ler `/sys/kernel/debug/regmap/dummy-ao-secure*/registers`. O aparelho sumiu da rede durante essa leitura.

## 2026-12-26/27 — Nuvio

- Pedido: um app no estilo do Stremio. **Descartados:** o Stremio oficial (GTK 4.20; o Debian 13 tem o 4.18), o Nuvio Desktop
  (Kotlin, só x86), o Stremio Native (OpenGL 3.3) e o StremNX (OpenGL 3). Ficou o Nuvio Legacy, em C com SDL2 e GLES 2.
- Do jeito que vem, fazia 7 a 10 quadros/s em 1080p. O peso era o cálculo por pixel dos degradês. Com os shaders reescritos,
  chegou a 60 em 720p, mas a ~30 em 1080p: a interface ficou em 720p, e o vídeo, em 1080p num plano separado.
- **HEVC no decodificador:** a trava no fim do vídeo, que deixou o HEVC do Kodi na CPU, é contornada com uma espera limitada a 1 s
  no libavcodec. A mesma correção pode servir para o Kodi; não foi testada.
- **Memória de vídeo:** guardar os quadros importados entre um vídeo e outro esgotava o CMA por volta do sexto. Agora são soltos
  ao parar, ao saltar e ao trocar de formato: 12 vídeos seguidos sem erro.
- Uso, números e limites em [11-nuvio.md](11-nuvio.md).
- **Kodi fora do aparelho:** com o Nuvio no lugar, o Kodi foi desinstalado (671 MB). O `install.sh` ganhou o `--sem-kodi`,
  conferido num contêiner com os comandos do sistema simulados.
- **Tela preta no vídeo:** apareceu depois de ~4 h ligado, logo após o HEVC falhar por falta de memória contínua, e sumiu ao
  religar. Causa em aberto. As fotos de teste (`kmsgrab`) leem os planos na memória e não provam o que chega à TV: conferir
  sempre na tela.
- **Fantasma nas letras sobre o vídeo:** o alfa pré-multiplicado do OpenGL era multiplicado de novo pelo chip. Achado com telas
  numeradas na TV (mesmas letras, com e sem ampliação, com e sem vídeo). Descartado: o bit do chip para isso, que deixa a
  imagem rosada. Corrigido no app.
- **Comparar letra branca só sobre fundo escuro:** a primeira rodada, sobre um fundo quase branco, fez a versão certa parecer ruim.
- **Não repetir:** ler os registradores da VPU por `/dev/mem` com vídeo tocando. O aparelho deixou de aceitar comandos por SSH.
  Ele também travou uma vez numa medição com `glFinish` e a GPU presa em 744 MHz; causa não provada.
- O sistema grava no disco a cada 10 minutos (`commit=600`): depois de copiar algo para teste, rode `sync`, ou um travamento
  deixa o arquivo corrompido.

## 2026-12-27 — Launcher próprio

- Pedido: um menu próprio, igual à "vitrine", só com atalhos escritos à mão, sem as funções de emulador. Uso, números e o que
  ficou de fora em [12-launcher.md](12-launcher.md).
- C++ com OpenGL ES 2, direto no KMS e no evdev (~4.900 linhas em `launcher/`). As telas foram comparadas com fotos do ES,
  pixel a pixel: mudam o relógio, alguns textos (trocados de propósito) e a altura de caixas com menos linhas.
- **Sai da memória enquanto um jogo roda.** O programa termina e o `launcher.sh` abre o atalho; na volta, o primeiro quadro sai
  em menos de meio segundo, no mesmo lugar.
- **Reserva testada sem querer:** na primeira vez no aparelho ele não abriu, caiu 5 vezes, e o ES entrou sozinho.
- **Arquivos embutidos com `.incbin` no ARM64:** com rótulos locais, o endereço do fim virava o do começo e tudo ficava com tamanho
  zero. No PC (x86) funcionava. Rótulos globais e ocultos resolvem; o workflow abre o programa antes de publicar.
- **Sinais:** bloqueie o SIGTERM antes de abrir o EGL. O Mesa cria threads próprias, e o sinal entregue a uma delas mata o
  programa sem devolver o teclado e o modo do console.
- **Dono do tty1:** o systemd avisa todos os processos do serviço ao mesmo tempo. Se o script que abriu o terminal sai antes do
  programa, o kernel derruba o programa no meio. O script espera (`trap`).
- **systemd:** `Conflicts=` não ordena; sem `After=`, os dois menus disputam a tela na troca. Sem `RestartMode=direct`, o
  `OnFailure=` dispara na primeira queda, e não depois da quinta.
- **Volume:** a placa de som aparece depois do menu, e o `alsa-restore` repõe o volume salvo por último. Por isso ele é acertado
  antes de abrir cada atalho, e não ao iniciar.

## 2026-12-27 — VitaU2: Need for Speed Underground 2

- Pedido: tentar o VitaU2, feito para o PS Vita. O jogo usa poucas funções do sistema do Vita (~60 de vídeo), então saiu mais barato
  imitar o Vita (`build/vitau2/`) do que reescrever o desenho. Uso, números e o que falta testar em
  [05-jogos-nativos.md](05-jogos-nativos.md#need-for-speed-underground-2-vitau2).
- **De 20–25 para 26–30 quadros/s em 720p**, com: OpenGL numa thread própria; vértices parados guardados na placa
  (a escrita do jogo é percebida com `mprotect`); shaders mais curtos para a cidade; brilho em metade da resolução; última cena
  desenhada direto na tela.
- **Textura relida da placa:** sem o filtro definido antes do `glTexImage2D`, o Mesa erra o número de níveis e refaz a textura.
- **Sem ganho:** `mesa_glthread` e mais áreas de trabalho no lima (`LIMA_CTX_NUM_PLB` 4 e 16). O limite é a placa: ~34 ms por quadro
  em 720p.
- **Trava de 30:** contar as atualizações da TV (`DRM_IOCTL_WAIT_VBLANK`) dá ritmo parelho. O jogo avisa quando está no mundo;
  os menus ficam livres.
- **Botão Xbox:** ao voltar da corrida o jogo se reabre por `/proc/self/exe`, e o processo passava a se chamar `exe`. O nome é fixado
  ao abrir, senão o `btv9-hold-exit` não o acharia.
- **exFAT não aceita `:`** no nome, e o jogo procura `ux0:data`: é um atalho simbólico na pasta do programa.

## 2026-12-29 — Mario Party 1, 2 e 3 (Trinity)

- Pedido: instalar o mario-party-trinity-recomp. O programa pronto é só x86 com Vulkan, então virou um port. Uso, números e o que
  falta testar em [05-jogos-nativos.md](05-jogos-nativos.md#mario-party-1-2-e-3-trinity).
- **O vídeo é a única troca grande.** O RT64 saiu e entrou o glide64mk2, que já desenhava N64 em OpenGL ES 2. O que o jogo recompilado tem
  de diferente do console: listas de desenho e imagens acima dos 16 MB (o plugin cortava os endereços) e os comandos extras do RT64
  (`0x64`), que o plugin agora lê.
- **Defeitos do plugin achados nas fotos:** imagens carregadas aos pedaços saíam trocadas (o endereço andava a cada carga); texto em
  faixas perdia uma linha por faixa quando ampliado; fundos que começam um pixel fora da tela sumiam.
- **Conferir muitos minijogos:** o projeto original tem um mecanismo que leva a qualquer cena. Um piloto (`BTV9_ROTEIRO`) usa isso, joga
  sozinho e tira fotos. Os minijogos do próprio Mario Party 3 só começam se a cena for pedida com o parâmetro `0x14`.
- **ROM do Mario Party 3:** o jogo regravava uma cópia de 32 MB a cada abertura. O lançador põe um atalho no lugar.
- **Controle virtual em teste:** se o teste acaba antes do roteiro, o controle continua apertando botões no menu. Encerre os dois juntos.

## 2026-12-30 — Atualização geral e pacotes sem uso

- **Atualizados:** Loveseat 1.2.1, Mario Party Trinity 0.2.30 e NuWorld 0.12.0. O Debian já estava quase em dia. Nuvio, OpenLara, VitaU2,
  GTA 2, Super Mario 64 e NXEngine não tinham novidade; o player do YouTube, a Mesa e a SDL2 próprias seguem as versões do Debian 13.
- **Trinity:** a versão nova trocou a tela inicial por cinco telas próprias em RmlUi, que a camada do BTV9 deixa de fora. Mesmo ritmo de
  quadros da anterior em dois minijogos e num tabuleiro. O `build-mptrinity.sh` não atualizava os subprojetos ao trocar de
  versão, porque os patches da montagem ficam dentro deles; agora eles voltam ao original antes.
- **NuWorld:** o renderizador da Mali-450 já está no `main` do fork, junto com a 0.12.0 do projeto original. O script passou a usar um
  commit fixo de lá, e não mais o ramo `btv9-gl21`. Mesma velocidade da anterior em The Gauntlet e Jungle Rumble.
- **Parados de propósito:** o Lighthouse, porque o commit em uso é mais novo que a última versão estável (1.2.2) e a versão em
  desenvolvimento muda os arquivos extraídos do cartucho e o formato dos salvamentos; e o kernel, que só se troca com a TV e uma
  mídia de resgate por perto ([10-kernel.md](10-kernel.md)).
- **Pacotes:** saíram 96 (~300 MB), quase todos bibliotecas de um jogo já desinstalado. No Armbian do ophub todo pacote consta como
  instalado à mão, então o `apt autoremove` não acha nada. O caminho foi marcar as bibliotecas como automáticas numa **cópia** do
  `extended_states` e simular com `apt-get -s -o Dir::State::extended_states=CÓPIA autoremove`, mantendo as que os programas de
  `/opt` pedem (`objdump -p`). A Noto Extra (334 MB) fica: é dependência do `retroarch-assets`.
- **`apt-file`:** fazia cada `apt update` baixar o índice de arquivos do Debian inteiro. Sem ele, as listas caíram de 124 para 65 MB.
- **`doom.sh`:** o do aparelho já abria fases extras sobre o jogo de base certo, e o do repositório não: rodar o instalador
  desfaria isso. Agora são o mesmo arquivo.
- **Seis jogos que só existiam no aparelho** (instalados em 26/11) entraram no repositório: Super Mario World, Super Metroid, Zelda: A Link
  to the Past, Perfect Dark, Diablo e WipEout. As fontes daquela compilação não foram guardadas; a versão e os ajustes de cada um saíram
  dos próprios binários, que tinham os símbolos.
  - **Super Nintendo:** o último commit de cada projeto com `-O2 -mcpu=cortex-a53` dá as mesmas funções e os mesmos dados (no
    Super Metroid, uma função só muda de endereços). Os lançadores daqui trocam a `btv9-opaque-sdl.so`, que gastava um desenho por
    quadro, pela `btv9-opaque.so`.
  - **Diablo:** é o pacote ARM64 oficial da versão 1.5.5, byte a byte.
  - **Perfect Dark:** a adaptação para GLSL 1.20 foi reescrita e mede igual à antiga na primeira missão: 60 quadros/s em 720x480 e 40–55 em
    720p. Sem `ExclusiveFullscreen=1`, o jogo ignora o 720x480 e desenha em 720p.
  - **WipEout:** o GLEW não existe no OpenGL ES; um cabeçalho com o mesmo nome carrega os VAOs pela extensão, sem mexer no projeto. Na
    tela "Select race type", o modelo que substituía o da versão de PC não cabia na tela; agora é outro.

## 2026-12-30 — Launcher: 12 itens na tela inicial e uma página só de jogos

- Pedido: 12 itens na tela inicial (aplicativos, jogos recentes e, no fim, **Mais**) e todos os jogos numa página só, em ordem
  alfabética, sem abas. O nome da seção também saiu de baixo do título na tela inicial.
- As miniaturas ficaram do mesmo tamanho: cabem 8 inteiras, e a fileira desliza para mostrar as outras.
- A ordem não diferencia maiúsculas nem acentos. Um jogo escrito em duas seções aparece uma vez.

## 2026-12-30 — Home do controle remoto

- **O Home segurado por 3 s não fechava nada.** O `btv9-hold-exit` estava certo; quem falhava era o `nec-remote`, que soltava a tecla
  com 200 ms sem repetição. As repetições vêm a cada ~110 ms, e o ruído engole duas seguidas a cada 1 ou 2 s. Agora o Home espera
  700 ms. As outras teclas seguem com 200 ms, para o menu parar assim que se solta a seta.
- **Filtro de ruído:** numa gravação do sinal bruto de `/dev/lirc0`, 6 blocos não davam nada. Com o limite dos pulsos em 400 µs (era
  200), são 3, e 3 toques a mais são reconhecidos (34 em vez de 31).
- O Home segurado leva à tela inicial do launcher, também a partir da página de jogos.
