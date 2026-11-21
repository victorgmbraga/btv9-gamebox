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
| `build/build-es.sh [--deploy\|--rollback]` | EmulationStation do [fork](https://github.com/victorgmbraga/EmulationStation) (branch `btv9`) com GLES 2.0 |
| `build/build-cores.sh [--deploy\|--rollback] NÚCLEO... \| all` | núcleos libretro com commits conhecidos (ex.: ECWolf fixo em `cdba5cd`, o mais novo quebra os menus) |
| `build/build-sm64.sh ROM [--deploy]` | Super Mario 64 (sm64ex `d7ca2c0` + patch) |
| `build/build-lighthouse.sh [--deploy]` | Banjo-Kazooie (Lighthouse `9ad3b27` + patch GL 2.1, `-mcpu=cortex-a53`) |
| `build/build-mupen64plus.sh [--deploy]` | Nintendo 64: mupen64plus 2.6.0 em `/opt/btv9/mupen64plus` (recompilador ARM64, vídeo Rice GLES2 + patch 4:3, RSP HLE, sem Vulkan) |

`--deploy` guarda a versão anterior (`.prev`) e `--rollback` volta para ela. O instalador baixa os núcleos
do buildbot do libretro; os compilados aqui (em `/usr/local/lib/libretro`) têm prioridade, então o
`build-cores.sh --deploy ecwolf` basta para trocar só o ECWolf.

## Ferramentas

| Ferramenta | Para |
|---|---|
| `tools/plan-roms.py` + `tools/apply-roms.py` | organizar uma pasta de ROMs nas pastas do cartão (planeja, depois copia) |
| `tools/check-romsets.py`, `tools/check-fbneo.py` | conferir romsets `.zip` contra os DATs do MAME 2003/FBNeo (por CRC) |
| `tools/pixel-icons.py`, `pixel-switches.py`, `flat-frames.py` | gerar os ícones e molduras pixel-art do fork do ES |
| `tools/vpad.py`, `tools/dev/vkeyd.py` | controle/teclado virtual (uinput) para testar o ES por SSH, sem controle |
| `tools/check-publico.sh` | antes de publicar um fork: procura chaves, senhas, IPs e ROMs no histórico do git |

## Atualizações do EmulationStation

O aparelho baixa sozinho os releases `btv9-*` do fork (menu **Procurar atualizações**). Num fork seu, o
workflow do GitHub Actions do repositório do ES compila e publica o release; troque `REPO=` em
`files/rootfs/opt/btv9/es-update.sh` para apontar para ele.
