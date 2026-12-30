# 6. Compilar no PC

Nada é compilado no aparelho (só o `btv9-opaque.so`, um arquivo C). Os scripts de `build/` compilam num
contêiner **Debian 13 ARM64** — as mesmas bibliotecas do BTV9 — e enviam o resultado por SSH.

## Requisitos

- Docker com suporte a `linux/arm64`:
  - **Mac com Apple Silicon**: [Colima](https://github.com/abiosoft/colima) (`colima start --vm-type vz`) ou
    Docker Desktop — roda nativo;
  - **PC x86**: Docker + emulação (`docker run --privileged --rm tonistiigi/binfmt --install arm64`) — funciona,
    mas é bem mais lento.
- Acesso SSH ao aparelho como root (chave SSH recomendada).
- Variáveis:

```bash
export BTV9_HOST=root@IP-DO-APARELHO     # para --deploy/--rollback
export BTV9_WORK=~/btv9-work             # opcional: onde ficam fontes e compilações (padrão: ./work)
```

## Scripts

| Script | O que faz |
|---|---|
| `build/build-es.sh [--deploy\|--rollback]` | EmulationStation do [fork](https://github.com/victorgmbraga/emulation-station-btv9) (branch `main`) com GLES 2.0, `-mcpu=cortex-a53` e patch de repouso (`emulationstation-btv9-idle.patch`) |
| `build/build-launcher.sh [--deploy\|--rollback]` | o launcher deste repositório (`launcher/`), em `/opt/btv9/launcher` (ver [12-launcher.md](12-launcher.md)) |
| `build/build-mesa.sh [--deploy\|--rollback]` | Mesa 25.0.7 (driver Lima otimizado para Mali-450, OpenGL 2.1 + GLES 2 + Wayland) em `/opt/btv9/mesa` |
| `build/build-sdl2.sh [--deploy\|--rollback]` | SDL2 2.32.4 com escalonador KMS em hardware (`BTV9_KMS_HEIGHT`) em `/opt/btv9/sdl2` |
| `build/build-cores.sh [--deploy\|--rollback] NÚCLEO... \| all` | núcleos libretro com `-mcpu=cortex-a53` e commits conhecidos |
| `build/build-sm64.sh ROM [--deploy]` | Super Mario 64 (sm64ex `d7ca2c0` + patch) |
| `build/build-lighthouse.sh [--deploy]` | Banjo-Kazooie (Lighthouse `9ad3b27` + patch GL 2.1, `-mcpu=cortex-a53`) |
| `build/build-re3.sh PASTA [--deploy]` | re3, a partir da sua pasta dele (o script não baixa), em `/opt/btv9/re3`; `--rollback` volta |
| `build/build-revc.sh PASTA [--deploy]` | reVC, do mesmo jeito, em `/opt/btv9/revc`; `--rollback` volta |
| `build/build-snesrev.sh smw\|sm\|zelda3 [ROM] [--deploy]` | Super Mario World, Super Metroid ou Zelda: A Link to the Past, em `/opt/btv9/<jogo>` (ver [05-jogos-nativos.md](05-jogos-nativos.md#super-mario-world-super-metroid-e-zelda-a-link-to-the-past)) |
| `build/build-perfectdark.sh [--deploy]` | Perfect Dark em `/opt/btv9/perfectdark` (ver [05-jogos-nativos.md](05-jogos-nativos.md#perfect-dark)) |
| `build/build-diablo.sh [--deploy]` | Diablo e Hellfire (DevilutionX): só baixa o pacote oficial e instala em `/opt/btv9/devilutionx` (ver [05-jogos-nativos.md](05-jogos-nativos.md#diablo-e-hellfire)) |
| `build/build-wipeout.sh [--deploy]` | WipEout em `/opt/btv9/wipeout` (ver [05-jogos-nativos.md](05-jogos-nativos.md#wipeout)) |
| `build/build-gta2.sh [--deploy]` | GTA 2 (gta2_re) em `/opt/btv9/gta2` (ver [05-jogos-nativos.md](05-jogos-nativos.md#gta-2)) |
| `build/build-openlara.sh [--deploy]` | OpenLara (Tomb Raider 1, 2 e 3) em `/opt/btv9/openlara` (ver [05-jogos-nativos.md](05-jogos-nativos.md#tomb-raider-openlara)) |
| `build/build-nuworld.sh [--deploy]` | protótipo do Crash: The Wrath of Cortex (NuWorld) em `/opt/btv9/nuworld`, do [fork](https://github.com/victorgmbraga/crashwoc-nuworld-wasm) com o renderizador da Mali-450 |
| `build/build-vitau2.sh [--deploy\|--mapas PASTA]` | VitaU2 (Need for Speed Underground 2) em `/opt/btv9/nfsu2`; `--mapas` prepara os mapas da sua cópia do jogo (ver [05-jogos-nativos.md](05-jogos-nativos.md#need-for-speed-underground-2-vitau2)) |
| `build/build-mptrinity.sh PASTA [--deploy]` | Mario Party 1, 2 e 3 num programa só (mario-party-trinity-recomp), a partir da pasta das suas ROMs, em `/opt/btv9/mptrinity` (ver [05-jogos-nativos.md](05-jogos-nativos.md#mario-party-1-2-e-3-trinity)) |
| `build/build-cattube.sh [--deploy]` | app de YouTube (Loveseat) em `/opt/btv9/cattube` (ver [08-kodi.md](08-kodi.md#youtube-sem-o-kodi-loveseat)) |
| `build/build-mpv.sh [--deploy\|--rollback]` | player do app de YouTube, com o decodificador do S905X sem cópia de quadros, em `/opt/btv9/mpv` |
| `build/build-kodi.sh [--deploy\|--rollback]` | Kodi 21.2 com ajustes para este aparelho, em `/opt/btv9/kodi` (ver [08-kodi.md](08-kodi.md)) |
| `build/build-meson-vdec.sh [--deploy]` | módulo do decodificador de vídeo corrigido, só para o kernel fixado no script (ver [10-kernel.md](10-kernel.md)) |
| `build/build-nuvio.sh [--deploy\|--rollback]` | Nuvio (filmes e séries com complementos do Stremio) em `/opt/btv9/nuvio`, com libmpv e libavcodec próprias (ver [11-nuvio.md](11-nuvio.md)) |
| `build/build-mupen64plus.sh [--deploy]` | Nintendo 64: mupen64plus 2.6.0 em `/opt/btv9/mupen64plus` (recompilador ARM64, vídeo Rice GLES2 + patch 4:3, RSP HLE, sem Vulkan) |

`--deploy` guarda a versão anterior (`.prev`) e `--rollback` volta para ela. O instalador baixa os núcleos
do buildbot do libretro; os compilados aqui (em `/usr/local/lib/libretro`) têm prioridade, então o
`build-cores.sh --deploy tyrquake` basta para trocar só o TyrQuake.

Patches de jogos específicos ficam em `build/patches/jogos/<jogo>/`: `sm64ex` (Super Mario 64), `lighthouse` (Banjo-Kazooie), `mptrinity` (o plugin de vídeo do Mario Party),
[`re3`](../build/patches/jogos/re3/LEIA-ME.md) e [`revc`](../build/patches/jogos/revc/LEIA-ME.md). Os de uso geral ficam em `build/patches/`.

## Ferramentas

| Ferramenta | Para |
|---|---|
| `tools/plan-roms.py` + `tools/apply-roms.py` | organizar uma pasta de ROMs nas pastas do cartão (planeja, depois copia) |
| `tools/check-romsets.py`, `tools/check-fbneo.py` | conferir romsets `.zip` contra os DATs do MAME 2003/FBNeo (por CRC) |
| `tools/pixel-icons.py`, `pixel-switches.py`, `flat-frames.py` | gerar os ícones e molduras pixel-art do fork do ES |
| `tools/vpad.py`, `tools/dev/vkeyd.py` | controle/teclado virtual (uinput) para testar o ES por SSH, sem controle |
| `tools/check-publico.sh` | antes de publicar um fork: procura chaves, senhas, IPs e ROMs no histórico do git |

## Atualizações do menu

O aparelho baixa sozinho os releases do menu em uso (menu **Procurar atualizações**): `btv9-*` do fork do EmulationStation ou
`launcher-*` deste repositório. Nos dois, o workflow do GitHub Actions compila e publica o release. Num fork seu, troque o
`REPO=` do menu em `files/rootfs/opt/btv9/es-update.sh` para apontar para ele.
