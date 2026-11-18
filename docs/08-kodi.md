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

As configurações só são copiadas se ainda não existirem (`--reconfigurar` volta ao padrão).

## Desempenho (medido no BTV9, 1080p 30 qps)

O Kodi do Debian decodifica vídeo **na CPU** (o decodificador do S905X, `meson_vdec`, não é usado por ele):

| Formato | CPU do Kodi (400% = 4 núcleos) | Temperatura |
|---|---|---|
| H.264 | ~180% | 71 °C |
| VP9 | ~160% | 71 °C |
| HEVC | ~280% | 76 °C |

Todos em tempo real; em 720p (a resolução da tela) sobra mais folga. O Kodi ocupa ~200–250 MB de RAM.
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
