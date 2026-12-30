# 11. Nuvio (filmes e séries com complementos do Stremio)

O sistema **TV e mídia** (ou a tela inicial do [launcher](12-launcher.md)) pode abrir o
[Nuvio Legacy](https://github.com/iqui27/nuvio-native-legacy) (C, SDL2 e GLES 2, licença GPL-3), um app de filmes e séries no estilo do Stremio, feito para TVs antigas. Aqui ele foi adaptado para a
Mali-450: a interface é desenhada em 1080p a 60 quadros/s, e o vídeo, em até 1080p, sai do decodificador do S905X direto para
um plano da tela, atrás dela.

O repositório não traz nenhuma fonte de vídeo nem chave. Sem um complemento configurado, o app só mostra o catálogo.

## Instalar

No PC (Docker, ver [06-compilar.md](06-compilar.md)):

```bash
BTV9_HOST=root@IP build/build-nuvio.sh --deploy
```

Depois, rode o `install.sh` de novo no aparelho, com as mesmas opções da primeira vez: ele põe o Nuvio no menu e recompila o
`btv9-hold-exit`, que fecha o app pelo botão Xbox ou pelo Home. Sem o app instalado, a entrada não aparece. No launcher,
escreva o atalho: `Nuvio | /opt/btv9/midia/Nuvio.sh`.

- **Precisa** do Mesa e do SDL2 do BTV9 (`build/build-mesa.sh` e `build/build-sdl2.sh`). O módulo de vídeo corrigido
  (`build/build-meson-vdec.sh`) evita vídeos que abrem com a tela preta e o HEVC que trava depois de um salto. Só foi testado
  com os três.
- **Desfazer:** `build/build-nuvio.sh --rollback` volta a versão anterior ou, se era a primeira, tira o app.
- **No lugar do Kodi:** para não instalar o Kodi, use `install.sh --sem-kodi` ([detalhes](02-instalador.md#sem-o-kodi)). Para só
  tirá-lo do menu, sem desinstalar, rode os comandos abaixo no aparelho; no launcher, basta um `#` na linha dele. O
  `install.sh` respeita essa escolha. Para voltar, faça o `mv` ao contrário.

  ```bash
  sudo mv /opt/btv9/midia/Kodi.sh /opt/btv9/midia/Kodi.sh.antes-nuvio.bak
  sudo systemctl restart emulationstation
  ```

## Complementos

O login do Nuvio depende de chaves que só o projeto dele tem. Por isso, aqui ele roda em **modo local**: o histórico e a
sua lista ficam no aparelho, e os complementos vêm de um arquivo, `~/.local/share/nuvio/addons.txt`. É uma linha para cada um,
com o nome, uma tabulação e o endereço do `manifest.json`:

```
Cinemeta	https://v3-cinemeta.strem.io/manifest.json
Meu complemento	https://exemplo.com/configuracao/manifest.json
```

- Quando o arquivo existe, só vale o que está nele: mantenha a linha do Cinemeta, que é o catálogo.
- O endereço de muitos complementos leva a sua chave dentro. Deixe o arquivo só para você (`chmod 600`) e não o publique.
- O arquivo é lido quando o app abre.
- Depois do endereço, três colunas opcionais, também separadas por tabulação, dizem o que usar do complemento: fontes, catálogo
  e legendas, nesta ordem (`1` usa, `0` ignora). Sem elas, vale tudo o que ele oferece.

### Serviço de debrid (TorBox e outros)

O app fala direto com o serviço. A chave fica em `~/.local/share/nuvio/debrid.txt`, uma linha por serviço, no formato
`torbox=SUA_CHAVE` (também aceita `realdebrid`, `premiumize` e `alldebrid`; só o TorBox foi testado):

- Use o complemento de fontes **sem** a chave no endereço dele: assim só o serviço a recebe.
- Deixe o arquivo só para a sua conta (`chmod 600`) e não o publique.
- Exemplo com o Torrentio: `https://torrentio.strem.fun/language=portuguese%7Cqualityfilter=4k,threed,scr,cam/manifest.json`. O
  filtro tira o 4K e o 3D, que este aparelho não toca.
- Segurar OK em **Reproduzir** abre a lista de fontes, com filtro por idioma do áudio.
- Com um **Tamanho máximo** escolhido nos Ajustes, a escolha automática também evita fontes acima de 7 Mbit/s (~3 GB por hora),
  que travam no Wi-Fi. Se todas passam disso, toca a mais leve. Com o cabo de rede ligado, ou quando o app não sabe a duração,
  vale só o tamanho.
  Isso vale também para a fonte guardada do título: se for pesada demais, o app escolhe outra. A que você abre pela lista toca
  sempre, mas não volta sozinha pelo Wi-Fi.

O que está disponível em cada complemento e o direito de assistir são responsabilidade de quem configura.

### Legendas em português

1. Acrescente o OpenSubtitles, que não pede chave, ao `addons.txt` (com tabulações entre as colunas):

   ```
   OpenSubtitles v3	https://opensubtitles-v3.strem.io/manifest.json	0	0	1
   ```

2. No app, em Ajustes, escolha **Português** no idioma da legenda. A legenda passa a ser ligada sozinha quando o vídeo começa.

## Controles

| Remoto ou teclado | Controle de jogo | O que faz |
|---|---|---|
| setas, OK, Voltar | direcional, A, B | navegar |
| ← e → no player | direcional, LB/RB, LT/RT | voltar e avançar |
| volume e mudo | — | volume do app, com aviso na tela durante o vídeo |

Para fechar: Voltar duas vezes na tela inicial, o Home do remoto segurado 3 s ou o botão Xbox segurado 5 s (8BitDo: 1,5 s).

## Medido no aparelho

Uma rodada de cada, em quadros por segundo:

| Interface | Original em 1080p | Original em 720p | Primeira adaptação, 720p | Atual, 1080p |
|---|---|---|---|---|
| Parada | 10 | 20 | 60 | 59,6 |
| Trocando de fileira | 8 | 22 | 59,5 | 59,4 |
| Para os lados | 7 | 14 | 59,7 | 59,8 |
| Página do título | 7 | 18 | 60 | 60 |
| Rolando a página do título | — | — | 57,2 | 56,4 |
| Página de série, com episódios | — | — | 53,3 | 56 |
| Ajustes | — | — | 15–20 | 60 |
| Controles do player sobre o vídeo | — | — | 60 | 60 |

Na rolagem, na série e ao saltar no vídeo (55–58), quem segura é a CPU, não a resolução. Para voltar a interface a 720p, ponha
`BTV9_KMS_HEIGHT=720` no `Nuvio.sh`.

| Vídeo (arquivo local) | Onde decodifica | Quadros por segundo |
|---|---|---|
| H.264 1080p24 | decodificador | 24,0 |
| H.264 1080p60 | decodificador | 60,0 (3 perdidos na partida) |
| HEVC 1080p24, 8 e 10 bits | decodificador | 24,0 |

Durante o vídeo, com o menu aberto por trás: CPU entre 35% e 60%, 160 a 210 MB para o app, mais de 260 MB livres e ~70 °C.

Velocidade do Wi-Fi com um vídeo local 1080p24 tocando, mediana de trechos de 3 s alternados. A rede varia bastante (de 5 a 23
Mbit/s no mesmo teste), então vale a diferença, não o número:

| Interface durante o vídeo | Mbit/s |
|---|---|
| Em 1080p (legenda ou controles) | ~10 |
| Em 720p, com `NUVIO_FILME_720=1` | 11–12 |
| Fora da tela (nada por cima) | 13,1 |

## O que muda no código

- **Interface em 1080p (no mesmo patch, `malha*` em `gfx.c`):** em tela cheia, cada instrução por pixel custa ~0,85 ms dos 16,7 ms
  de um quadro. Os degradês, os véus e o miolo de cartões, painéis e vidros viram malhas com a conta feita nos vértices: o
  pixel fica com 1 a 5 instruções, e os shaders longos só rodam na borda de 1–2 pixels e nos cantos.
- **`nuvio-2.0.8-btv9.patch`:** cálculos dos degradês e recortes passados do pixel para o vértice, sem pontilhado; miniaturas
  reduzidas na CPU; player novo com a libmpv (`video_btv9.c`) e o plano de vídeo (`kmsvideo.c`); modo local; teclas da
  caixa. O quadro do vídeo e o da interface vão na mesma troca de tela: separados, um segurava o outro em 30 quadros/s.
- **Letras e botões limpos sobre o vídeo (no mesmo patch):** o chip mistura cor × alfa, e o OpenGL já entrega a cor multiplicada:
  as bordas escureciam duas vezes e pareciam um "fantasma". Com vídeo na tela, uma passada final divide a cor pelo alfa e
  deixa a cor vazar 2 pixels para fora das bordas. Ela só roda onde há algo desenhado: na tela inteira, os controles do
  player caíam de 60 para 45–52 quadros/s; assim, ficam em 60.
- **Sem cópia das letras ao lado (no mesmo patch):** o S905X tem um defeito em que a transparência da interface sai desalinhada da
  cor depois de uma troca de modo, e letras e botões ganham um "fantasma" só com o vídeo atrás. O kernel sabe corrigir, mas só ao
  religar o plano da interface, o que o SDL nunca faz. O app o religa no primeiro quadro de cada vídeo; o registro mostra
  `[kms] interface religada para o video: ok`. Fotos por `kmsgrab` não mostram o defeito: só olhando a TV.
- **Interface fora da tela durante o filme (no mesmo patch):** o plano da interface lê 500 MB/s da memória mesmo vazio, e o Wi-Fi
  do aparelho perde velocidade com a memória ocupada. Sem nada por cima do vídeo, o plano é desligado e o app para de desenhar.
  Com uma legenda ou os controles, a interface volta em 1080p e, com a tela parada, é redesenhada 20 vezes por segundo. Para usar
  720p só durante o filme, o que poupa mais um pouco do Wi-Fi, exporte `NUVIO_FILME_720=1` no `Nuvio.sh`.
- **`mpv-0.40.0-libmpv-btv9.patch`:** a saída `vo=btv9`, que entrega cada quadro ao app na hora certa, sem passar pela GPU.
- **`ffmpeg-7.1-filmes-btv9.patch`:** o driver do HEVC pede 16 quadros de saída (com menos, para no cabeçalho) e às vezes trava
  no fim do vídeo. O player desiste em 1 s e segue. Também corrige tempos negativos, comuns em MP4.

Os dois últimos entram por cima dos patches que o `build-mpv.sh` já usa.

## Rede e privacidade

- **Registros:** o app original envia registros de uso ao projeto. Esta compilação não tem o endereço do servidor, então nada é
  enviado, mesmo com a opção ligada em Ajustes.
- **O que ele consulta:** os complementos configurados, os servidores de imagens deles, os avisos do projeto (GitHub) e o país da
  conexão (Cloudflare; na falta dela, ipapi.co), usado em "onde assistir".
- **Atualizações:** o aviso de versão nova fica desligado, porque só oferece pacotes para TVs Samsung e LG. Para atualizar,
  troque o `COMMIT` no `build-nuvio.sh`; o patch pode precisar de ajustes.

## Limites

- **Tela preta sem causa conhecida (27/12/2026):** depois de umas 4 horas ligado, o aparelho passou a mostrar o vídeo preto, com
  o registro normal. Voltou depois de religar na tomada. Se acontecer, religue e anote o que tocou antes.
- **HEVC lento depois de um salto:** falta o módulo de vídeo corrigido. O driver original para de responder em alguns vídeos e o
  app cai para a CPU, a 2 quadros/s ou menos ([causa](08-kodi.md)). O registro mostra `no answer from the driver`.
- **Falta de memória de vídeo:** se a memória contínua (CMA) está ocupada, o HEVC não abre no decodificador e cai para a CPU.
  Acontece em 720p e em 1080p, em que a interface ocupa uns 14 MB a mais dessa memória.
- Só foi testado com o controle remoto; o controle de jogo usa o `padteclas.py`, o mesmo do YouTube, mas
  não foi conferido aqui. Pela internet, valem os limites do Wi-Fi descritos em [08-kodi.md](08-kodi.md): prefira o
  cabo de rede.
- Os trailers estão desligados.
- Parte das sinopses vem em inglês, como o Cinemeta entrega.
- Para depurar, crie o arquivo `~/.local/share/nuvio/registrar`: o registro vai para `/tmp/nuvio.log`.
