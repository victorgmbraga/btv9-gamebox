# Instruções para agentes

Este repositório configura uma TV box **BTV9 / B9** (Amlogic S905X, GPU Mali-450 GLES2/GL 2.1, 1 GB de RAM, Armbian Debian 13 trixie ARM64) como console de jogos e mídia (EmulationStation ou o launcher próprio + RetroArch + jogos nativos + Kodi + CatTube).

Leia [README.md](README.md) e [docs/historico.md](docs/historico.md) antes de alterações estruturais.

## Regras inegociáveis

1. **Não alterar u-boot nem GPIO.** Os pacotes de kernel (`*-ophub`) ficam em `apt-mark hold`; nunca rodar `armbian-update`.
2. **Só pacotes compatíveis com Debian 13 (trixie).** Priorize desempenho e pouca RAM: evite serviços em segundo plano desnecessários.
3. **Não compilar no aparelho.** Compilações ARM64 devem usar os scripts de `build/` em contêiner `linux/arm64`.
4. **Privacidade e propriedade intelectual:** nunca incluir no repositório senhas, credenciais de Wi-Fi, chaves privadas, IPs da rede local, e-mail pessoal, EDID pessoal da TV, ROMs, BIOS, dados comerciais de jogos nem binários de Super Mario 64 / Banjo-Kazooie.
5. **Checagem obrigatória antes de push:** rode `tools/check-publico.sh` e só avance com a saída limpa.

## Decisões de vídeo, interface e mídia (manter salvo pedido explícito)

- **Menu, Kodi e CatTube em 1080p; jogos em 720p de propósito.** O kernel mantém `1280x720@60` para preservar FPS e escala inteira 3× de 240p nos jogos — não "corrigir" jogos para 1080p sem perguntar.
- **Menu "vitrine" (estilo TV box) com letra lisa, desenhado em 1080p:** opção `Interface` do `es_settings.cfg`; `classica` volta ao carrossel em pixel art. As telas dos jogos seguem com pixels nítidos.
- **Launcher próprio (`launcher/`, `docs/12-launcher.md`):** é o menu em uso no aparelho desde 2026-12-27, igual à vitrine e só
  com atalhos escritos à mão (`~/.config/btv9-launcher/atalhos.conf`): sem busca de jogos nem funções de emulador. O
  EmulationStation continua como padrão do instalador e como reserva no aparelho.
- **Visual pixel art nítido nos jogos:** use ampliação inteira com filtro `nearest`/point; não propor suavização (`Scale2x`, `xBR`, bilinear) como padrão.
- **CatTube em 1080p no aparelho:** 1080p60 com o player próprio (`build/build-mpv.sh`) e a rede pelo cabo. Pelo Wi-Fi, que a decodificação de 1080p60 derruba, vídeos de 60 fps ficam em 720p60 (`YouTube.sh`). A decimação para 30 fps vale só no `mpv` do Debian, usado quando falta o player próprio.
- **Nuvio: interface e vídeo em 1080p, a interface a 60 quadros/s.** O vídeo vai num plano da tela atrás da interface (`build/build-nuvio.sh`, `docs/11-nuvio.md`). O custo é por pixel: um efeito novo em tela cheia precisa ir para a malha (`gfx.c`), senão a interface cai a 30. Durante o filme ela sai da tela quando está vazia e fica em 720p quando há legenda ou controles, de propósito: em 1080p tira Wi-Fi do vídeo.
- **Kodi:** evitar comentários XML nos arquivos de configuração/skin (podem derrubar o Kodi ao abrir).

## Fluxo de trabalho

- Ao alterar arquivos diretamente no aparelho (via `BTV9_HOST`), crie antes um backup com sufixo `.antes-<motivo>.bak` e informe exatamente o que mudou.
- Antes de enviar algo ao aparelho, leia `local/btv9/REGRAS.md`, se existir (regras locais, fora do git).
- Não fazer nada além do solicitado sem perguntar.
- Commits assinados direto na `main` após `tools/check-publico.sh` (sem force push nem reescrita de histórico).
