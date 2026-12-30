# 3. Cartão de jogos

Os jogos ficam num cartão SD (ou pendrive) **exFAT** com o rótulo **`JOGOS`**, montado em `/media/JOGOS`.
Saves e estados salvos ficam na memória interna (`~/roms/saves` e `~/roms/states`): trocar o cartão não
apaga o progresso.

## Formatar

- **Windows**: Gerenciamento de disco → Formatar → exFAT, rótulo `JOGOS`.
- **macOS**: Utilitário de Disco → Apagar → ExFAT, nome `JOGOS`.
- **No aparelho**: `apt install exfatprogs && mkfs.exfat -L JOGOS /dev/sdX1` (confira o dispositivo com `lsblk`!).

Coloque o cartão no aparelho e rode `sudo ./install.sh` de novo: ele cria as pastas, o `LEIA-ME.txt`, o
Freedoom e os jogos livres.

## Pastas

| Pasta | Sistema | Arquivos | Núcleo |
|---|---|---|---|
| `nes/` | NES | `.nes .zip` | Nestopia |
| `snes/` | Super Nintendo | `.sfc .smc .zip` | Snes9x |
| `gb/`, `gbc/` | Game Boy / Color | `.gb .gbc .zip` | Gambatte |
| `gba/` | Game Boy Advance | `.gba .zip` | mGBA |
| `n64/` | Nintendo 64 | `.z64 .n64 .v64 .zip` | mupen64plus (standalone, vídeo Rice) |
| `mastersystem/` | Master System | `.sms .zip` | Genesis Plus GX |
| `megadrive/` | Mega Drive | `.bin .md .gen .smd .zip` | Genesis Plus GX |
| `segacd/` | Sega CD | `.chd .cue .iso` | Genesis Plus GX |
| `pcengine/`, `pcenginecd/` | PC Engine / CD | `.pce .zip` / `.chd .cue` | Beetle PCE Fast |
| `psx/` | PlayStation | `.chd .cue .pbp .m3u` | PCSX ReARMed |
| `atari2600/` | Atari 2600 | `.a26 .bin .zip` | Stella |
| `arcade/` | Fliperama (FBNeo) | `.zip .7z` | FBNeo |
| `mame/` | Fliperama (MAME 2003, romsets 0.78) | `.zip` | MAME 2003 / 2003-Plus |
| `doom/` | Doom, Heretic, Hexen e [fases extras](05-jogos-nativos.md) | `.wad` | dsda-doom |
| `bios/` | BIOS (não aparece no menu) | | |
| `nativos/` | dados dos [jogos nativos](05-jogos-nativos.md), uma pasta para cada | | |

Sistemas sem jogos não aparecem no menu. Depois de copiar jogos: **Start → Sair → Reiniciar o
EmulationStation**. O [launcher](12-launcher.md#atalhos) não lista as pastas: escreva um atalho para cada jogo.

## Telas dos jogos

A lista de jogos mostra à direita uma captura de cada jogo, em `<pasta do sistema>/media/<nome da ROM>.png`.
Para baixar as que faltam (precisa de internet; só baixa o que ainda não existe):

```bash
sudo -u user /opt/btv9/baixar-telas.py            # todos os sistemas em /media/JOGOS
sudo -u user /opt/btv9/baixar-telas.py /media/JOGOS snes gba   # só alguns
```

- Fonte: acervo [libretro-thumbnails](https://github.com/libretro-thumbnails) no GitHub ("Named_Snaps").
  O nome da ROM é procurado do jeito exato, depois pelo título sem região/versão (preferindo a mesma região).
- Arcade e MAME: o nome curto do `.zip` vira título pelo DAT do FBNeo (baixado uma vez para
  `/media/JOGOS/.btv9-cache`).
- Os jogos sem tela ficam em `media/sem-tela.txt`; uma imagem própria com o mesmo nome também serve (PNG).
- O ES desenha a tela em escala inteira (1x, 2x ou 1/2, 1/3...), centralizada em 320x288 da grade de
  640x360: os pixels saem todos do mesmo tamanho.
- No cartão exFAT cada arquivo ocupa pelo menos um bloco (128 KB): ~2.000 telas usam ~250 MB.

A arte dos consoles, na lista de sistemas, vem do tema (`theme/minui/<sistema>/console.png`): sprites CC0
do pacote "2D Arcade & Consoles Sprites - 93 Pack" (Polyy.AI, itch.io), recortados por
`tools/consoles-sprites.py` (a TV de "TV e mídia" vem do "3D Retro Tech Pack", também CC0; os pacotes não ficam no repositório, o script
recebe os dois `.zip` baixados).

## BIOS

Use as do **seu** console. Nomes esperados em `bios/`:

| Arquivo | Para |
|---|---|
| `PSXONPSP660.bin` (ou `scph5501.bin`) | PlayStation (sem ela o PCSX usa uma BIOS livre, menos compatível) |
| `bios_CD_U.bin`, `bios_CD_E.bin`, `bios_CD_J.bin` | Sega CD |
| `syscard3.pce` | PC Engine CD |
| `fbneo/neogeo.zip` | Neo Geo no FBNeo |

## Dicas

- **CHD** ocupa menos que `.bin/.cue` e é um arquivo só (PlayStation, Sega CD, PC Engine CD).
- Jogos de vários discos: coloque os discos numa pasta oculta (`psx/.multidisco/`) e crie um `.m3u`
  com os caminhos relativos; o menu mostra só o `.m3u`.
- Romsets de fliperama precisam bater com a versão do núcleo. `tools/check-romsets.py` e
  `tools/check-fbneo.py` conferem seus `.zip` contra os DATs (ver docs/06).
- Copiando do macOS: `dot_clean -m /Volumes/JOGOS` antes de ejetar (remove os arquivos `._*`).

## Copiando pelo Mac

O macOS cria, ao copiar para exFAT, um arquivo `._NOME` (4 KB, só metadados) ao lado de cada arquivo, além das
pastas `.Spotlight-V100`, `.Trashes` e `.fseventsd`. O EmulationStation não mostra arquivos que começam com
ponto, mas eles ocupam espaço e confundem verificações. Para limpar, no Mac: `dot_clean -m /Volumes/JOGOS`;
no aparelho: `find /media/JOGOS -name '._*' -type f -delete`.
