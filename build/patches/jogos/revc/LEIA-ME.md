# Ganchos do BTV9 para o reVC

Ajustes para rodar o reVC na Mali-450, no mesmo formato dos do [re3](../re3/LEIA-ME.md). Não vêm aqui o código do reVC, o
binário nem os dados do jogo, e nada disso é baixado pelos scripts: você usa a sua pasta do reVC e a sua cópia do jogo.

| Arquivo | O que é |
|---|---|
| `../../librw-mali450.patch` | quase todo o ganho de desempenho: patch do librw, o motor gráfico (MIT), o mesmo do re3 |
| `src/btv9revc.cpp`, `src/btv9.h` | código próprio: limite de memória da cidade, gotas de chuva, limitador de quadros, tamanho da tela com o KMS |
| `src/btv9bench.cpp`, `bench-rota.sh` | código próprio: benchmark numa rota fixa pelas ruas, com troca de ilha |
| `revc-ganchos.patch` | só as chamadas para esses arquivos e ajustes de shader; sem linhas de contexto |
| `originais.sha256` | confere se a sua pasta é a versão certa antes de aplicar |

## Compilar

```bash
build/build-revc.sh /caminho/da/sua/pasta/reVC --deploy
```

A pasta precisa ser a versão SDL2 no commit `b9f0b23` (ramo `miami-sdl2`), sem alterações, com o `vendor/librw` em
`81c9426`. O script confere os arquivos, trabalha numa cópia (`work/src/revc-btv9`), gera os `.inc` dos shaders e compila.
O jogo usa o Mesa e o SDL2 do BTV9 (`build/build-mesa.sh` e `build/build-sdl2.sh`). O passo a passo com os dados do jogo
está em [docs/05-jogos-nativos.md](../../../../docs/05-jogos-nativos.md#revc).

## Memória

O jogo reserva metade da RAM livre para os dados da cidade. No aparelho, cada MB reservado custa uns 6 MB, por causa das
texturas da GPU, e a RAM acabava na troca de ilha. O limite agora é fixo, em 40 MB.

Medido em 25/12/2026 numa rota de 3,9 km, a 35 m/s, com o cache limpo antes de cada rodada:

| Limite | Rodadas | Média | Travadas acima de 100 ms, somadas | Maior travada |
|---|---:|---:|---:|---:|
| mais de 200 MB (o que o jogo escolhe com muita RAM livre) | 4 | — | a RAM se esgota; nenhuma terminou a rota | — |
| 95 MB | 5 | 25,5–27,4 fps; uma não terminou, por falta de RAM | 9–18 s | 2,4–11,7 s |
| **40 MB** | 6 | 29,4–29,6 fps | 0,8–1,3 s | 0,3–0,6 s |

As travadas não contam o primeiro quadro da rota (~0,9 s). O executável deste repositório fez duas rodadas com 40 MB e a
de 95 MB que não terminou; as outras são do protótipo do benchmark, com a mesma rota.

Ler os dados da memória interna, no lugar do cartão, só encurta a abertura (de 13,6 para 9,1 s até a cidade); os engasgos
não mudam. O re3 calcula a memória do mesmo jeito, mas só usa até 55 MB e não precisa do limite.

## Variáveis

| Variável | Uso |
|---|---|
| `BTV9_KMS_HEIGHT=360` com `BTV9_ALTURA=0` | desenha em 640x360 e amplia pelo controlador de vídeo (perfil recomendado) |
| `BTV9_ALTURA=<linhas>` | sem o KMS: resolução interna ampliada pela GPU (padrão 360) |
| `BTV9_STREAM_MB=<MB>` | muda o limite de memória da cidade (padrão 40) |
| `BTV9_ARENA=0` | desliga a geometria agrupada |
| `BTV9_BENCH=1`, `BTV9_BENCH_OUT=<arquivo>`, `BTV9_BENCH_DIST=<metros>` | roda o benchmark, grava o resumo e encurta a rota |

Para repetir a medição, copie [bench-rota.sh](bench-rota.sh) para o aparelho e rode como root (ele fecha o menu e o reabre
no fim), por exemplo com `bash bench-rota.sh 40 95 95 40`.
