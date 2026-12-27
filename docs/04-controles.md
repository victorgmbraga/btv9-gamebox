# 4. Controles e menus

O BTV9 não tem Bluetooth funcionando: use controle **USB**. Testados:

- Xbox Series S|X (cabo USB);
- qualquer controle num adaptador **8BitDo USB** em modo XInput (aparece como "Xbox 360 pad");
- **8BitDo Ultimate 2C** pelo receptor 2.4 GHz (aparece como "8BitDo Ultimate 2C Wireless Controller", `2dc8:310a`).

O **controle remoto original** (2.4 GHz) também funciona, como teclado: ver
[docs/09-controle-remoto.md](09-controle-remoto.md).

Todos já vêm configurados (EmulationStation, launcher e RetroArch). Outro controle: na primeira vez o
EmulationStation pede para configurar os botões; no launcher, use **Configurar controle** se algum botão sair trocado; no
RetroArch, o menu **Controles**.

Se o controle desconecta sozinho com frequência (`dmesg` mostra *disconnect*), o problema costuma ser o
cabo ou a energia da porta USB: use um cabo curto ou um hub com fonte.

## No menu

Vale para o EmulationStation. O [launcher](12-launcher.md#botões-e-menus) usa os mesmos botões, sem o Select.

| Botão | Ação |
|---|---|
| A (baixo) / B (direita) | entrar / voltar (padrão Xbox, nos dois controles) |
| LB / RB | página anterior / próxima |
| Start | menu: Wi-Fi, Procurar atualizações, Interface, Desligar/Reiniciar |
| Select | opções da lista (favoritos, filtros) |

- **WI-FI**: lista as redes, pede a senha com teclado na tela, esquece redes salvas.
- **PROCURAR ATUALIZAÇÕES**: baixa versão nova do menu (instala ao reiniciar o menu) e atualiza
  os pacotes do Debian (sem kernel/Device Tree). Se o sistema pedir, oferece reiniciar.
- **Escurecer a tela após**: tempo até escurecer (0 = nunca).

## Nos jogos (RetroArch)

| Botão | Ação |
|---|---|
| **Xbox** (aperto curto) | abre o menu do RetroArch: continuar, reiniciar, salvar/carregar estado, controles, fechar |
| **Xbox segurado 5 s** (Home do 8BitDo: 1,5 s) | fecha o jogo e volta ao menu (vale também para os jogos nativos, o Kodi, o YouTube e o Nuvio). O 8BitDo desliga com o Home segurado por ~3 s, por isso o tempo menor. No controle remoto, o mesmo vale para o **Home segurado 3 s** |

- No menu do RetroArch também vale o padrão Xbox: A (baixo) confirma, B (direita) volta
  (`menu_swap_ok_cancel_buttons`).
- Dentro dos jogos os botões seguem a **posição**: o botão de baixo do Xbox é o de baixo do console original
  (B no SNES, X no PlayStation), o da direita é o da direita (A no SNES) etc.
- O analógico esquerdo funciona como direcional quando o jogo não usa analógico.
- PlayStation: botões na posição do controle (□ = X do Xbox etc.); analógico forçado como direcional
  (remap em `~/.config/retroarch/config/remaps/PCSX-ReARMed/`).

## Jogos nativos

- **OpenTTD** usa mouse: enquanto ele está aberto, o controle vira mouse (`padmouse.py`): analógico
  esquerdo move, A/B clicam, LB/RB roda, direcional/analógico direito rolam o mapa.
- **YouTube** (CatTube) só entende teclado: enquanto ele está aberto, o controle manda as teclas do controle remoto
  (`padteclas.py`): direcional/analógico navegam, A = OK, B = Voltar, X apaga na busca, Y abre as opções do vídeo e,
  no player, LB/RB e LT/RT voltam/avançam 30 s e 90 s (ver [docs/08-kodi.md](08-kodi.md)).
- **Super Mario 64** e **Banjo-Kazooie** usam o controle direto (layout do N64 adaptado pelos próprios jogos).
