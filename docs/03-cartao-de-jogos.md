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
| `mastersystem/` | Master System | `.sms .zip` | Genesis Plus GX |
| `megadrive/` | Mega Drive | `.bin .md .gen .smd .zip` | Genesis Plus GX |
| `segacd/` | Sega CD | `.chd .cue .iso` | Genesis Plus GX |
| `pcengine/`, `pcenginecd/` | PC Engine / CD | `.pce .zip` / `.chd .cue` | Beetle PCE Fast |
| `psx/` | PlayStation | `.chd .cue .pbp .m3u` | PCSX ReARMed |
| `atari2600/` | Atari 2600 | `.a26 .bin .zip` | Stella |
| `arcade/` | Fliperama (FBNeo) | `.zip .7z` | FBNeo |
| `mame/` | Fliperama (MAME 2003, romsets 0.78) | `.zip` | MAME 2003 / 2003-Plus |
| `doom/` | Doom | `.wad` | dsda-doom |
| `bios/` | BIOS (não aparece no menu) | | |
| `nativos/` | dados de jogos nativos (Quake, Wolf3D, Cave Story) | | |

Sistemas sem jogos não aparecem no menu. Depois de copiar jogos: **Start → Sair → Reiniciar o
EmulationStation**.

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
