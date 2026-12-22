# Ganchos do BTV9 para o re3

Ajustes para rodar o re3 na Mali-450. Não vêm aqui o código do re3, o binário nem os dados do jogo, e nada disso é
baixado pelos scripts: você usa a sua pasta do re3 e a sua cópia do jogo.

| Arquivo | O que é |
|---|---|
| `../../librw-mali450.patch` | quase todo o ganho de desempenho: patch do librw, o motor gráfico (MIT), útil para qualquer programa que o use |
| `src/btv9re3.cpp`, `src/btv9.h` | código próprio: gotas de chuva, limitador de quadros, tamanho da tela com o KMS |
| `src/btv9bench.cpp` | código próprio: benchmark de 4 cenas pesadas, sem menu nem abertura |
| `re3-ganchos.patch` | só as chamadas para esses arquivos e ajustes de shader; sem linhas de contexto |
| `originais.sha256` | confere se a sua pasta é a versão certa antes de aplicar |

## Compilar

```bash
build/build-re3.sh /caminho/da/sua/pasta/re3 --deploy
```

A pasta precisa ser a versão SDL2 no commit `ead2747`, sem alterações, com o `vendor/librw` em `81c9426`. O script
confere os arquivos, trabalha numa cópia (`work/src/re3-btv9`), gera os `.inc` dos shaders e compila. O passo a passo com
os dados do jogo está em [docs/05-jogos-nativos.md](../../../../docs/05-jogos-nativos.md#re3).

## SDL2 e Mesa

O jogo depende dos patches de uso geral, que ficam em `build/patches/`:

- `sdl2-2.32.4-kms-scaler.patch` (`build/build-sdl2.sh`): idêntico ao do `btv9-re3`;
- `mesa-25.0.7-lima-btv9.patch` (`build/build-mesa.sh`): reúne `lima-bo-hash` e `lima-opt` do `btv9-re3`. O código
  resultante é o mesmo, fora um comentário.

## Variáveis

| Variável | Uso |
|---|---|
| `BTV9_KMS_HEIGHT=360` com `BTV9_ALTURA=0` | desenha em 640x360 e amplia pelo controlador de vídeo (perfil recomendado) |
| `BTV9_ALTURA=<linhas>` | sem o KMS: resolução interna ampliada pela GPU (padrão 360) |
| `BTV9_ARENA=0` | desliga a geometria agrupada |
| `BTV9_BENCH=<s>`, `BTV9_BENCH_OUT=<arquivo>` | roda o benchmark e grava o resultado |
| `BTV9_BENCH_SCENE`, `BTV9_BENCH_WEATHER`, `BTV9_BENCH_MODE=cruise`, `BTV9_BENCH_SNAP_DIR` | cenas, clima, trajeto antigo e capturas do benchmark |

## Desempenho

Benchmark de 4 cenas, 32 s, 640x360 pelo KMS, distância de visão 1,2 (medido em 25/11/2026 com o SDL2 e o Mesa acima):

| Versão | Média | p95 | Quadros até 34 ms | Pior |
|---|---:|---:|---:|---:|
| Antes do cache de estado no librw e das otimizações do Mesa | 23,2–23,7 fps | 54–55 ms | 3% | 89–97 ms |
| Final, limitador em 30 fps | 30,0–30,2 fps | 38–39 ms | 90–91% | 62 ms |
| Final, sem limitador | 33,3 fps | 37 ms | 90% | 56 ms |

O relatório completo está em [perf-2026-11-25.md](perf-2026-11-25.md). Para repetir a medição, copie
[bench-perf.sh](bench-perf.sh) para o aparelho e rode como root (ele fecha o menu e o reabre no fim). Os campos são
explicados no começo do script; o 12º (`360`) liga a ampliação pelo KMS:

```bash
BTV9_FRAME_LIMITER=1 bash bench-perf.sh teste:0:1.2:simple_ondemand:32:::::::360
```
