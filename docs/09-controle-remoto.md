# 9. Controle remoto original (2.4 GHz)

O controle que vem com o BTV9 funciona no Armbian como um **teclado comum**: as 28 teclas estão mapeadas e
testadas, e o **Power só desliga se ficar segurado por 5 s**. Quem faz isso é o serviço `nec-remote`, deste
repositório, porque os decodificadores de infravermelho do kernel falham com o ruído da linha.

O instalador já deixa tudo pronto (binário C compilado em `/usr/local/sbin/nec-remote`, mapa de teclas, serviço, regra udev e ajuste do
logind). A unidade só roda em aparelhos com o receptor IR do SoC (`/dev/lirc0`).

## Como o sinal chega

O controle não é USB nem Bluetooth: um módulo de rádio na placa converte o sinal em infravermelho NEC e o
injeta na linha do receptor IR do S905X.

1. O controle transmite em 2.4 GHz para o módulo verde soldado na placa ("905X mini V4.0"): Beken BK2451,
   cristal de 16 MHz, 5 pinos. O pareamento fica no próprio módulo.
2. O módulo gera quadros NEC (endereço `0x4040`) na linha do receptor IR, lida pelo driver `meson-ir`
   (`/dev/lirc0`).
3. A linha tem ruído: pulsos espúrios de 60 a 330 µs entre e dentro dos quadros. Os decodificadores do kernel
   perdem a maioria dos apertos e geram códigos falsos (principalmente `imon`).
4. O `nec-remote` lê os pulsos brutos de `/dev/lirc0`, descarta o ruído, decodifica o NEC e confere o checksum.
5. Cada código válido vira uma tecla no teclado virtual `nec-2g4-remote` (uinput), que o Kodi, o menu
   (ver abaixo) e o systemd-logind leem como um teclado.

Verificado no aparelho: `lsusb` não mostra nenhum dispositivo do controle, e as capturas brutas mostram quadros
NEC com líder de 9000 µs + 4500 µs.

## Arquivos

| Arquivo (no aparelho) | No repositório | Função |
|---|---|---|
| `/usr/local/sbin/nec-remote` | `build/daemons/nec-remote.c` | C (sem dependências): lê `/dev/lirc0`, filtra, decodifica NEC, escreve no uinput |
| `/etc/nec-remote.keymap` | `files/rootfs/etc/` | `address 0x4040` e linhas `<comando hex> KEY_*` |
| `/etc/systemd/system/nec-remote.service` | `files/rootfs/etc/systemd/system/` | o `ExecStartPre` desliga os protocolos do `rc` do meson-ir |
| `/etc/systemd/logind.conf.d/50-power-longpress.conf` | `files/rootfs/etc/systemd/logind.conf.d/` | `HandlePowerKey=ignore`, `HandlePowerKeyLongPress=poweroff` |

Variáveis de ambiente do programa: `NEC_LIRC` (padrão `/dev/lirc0`) e `NEC_KEYMAP` (padrão
`/etc/nec-remote.keymap`). Para diagnóstico, instale também `ir-keytable`, `v4l-utils` (traz o `ir-ctl`) e
`evtest`; o serviço não precisa deles.

## Mapa de teclas

Endereço NEC `0x4040`; todas confirmadas com `evtest` em 2026-11-18.

| Tecla no controle | Comando | Tecla Linux | Observação |
|---|---|---|---|
| Power | `0x4d` | `KEY_POWER` | toque curto ignorado; segurar 5 s desliga (logind) |
| Home | `0x1a` | `KEY_HOMEPAGE` | segurar 3 s fecha o jogo ou app aberto e volta ao menu |
| Voltar | `0x42` | `KEY_BACK` | |
| Menu | `0x45` | `KEY_MENU` | |
| ↑ ↓ ← → | `0x0b` `0x0e` `0x10` `0x11` | `KEY_UP` `KEY_DOWN` `KEY_LEFT` `KEY_RIGHT` | |
| OK | `0x0d` | `KEY_ENTER` | `KEY_ENTER` em vez de `KEY_OK`, por compatibilidade |
| Vol+ / Vol− / Mudo | `0x18` `0x17` `0x43` | `KEY_VOLUMEUP` `KEY_VOLUMEDOWN` `KEY_MUTE` | |
| Backspace | `0x0c` | `KEY_BACKSPACE` | |
| 0 a 9 | `0x00` a `0x09` | `KEY_0` a `KEY_9` | comando = dígito |
| TV | `0x15` | `KEY_TV` | |
| Filmes | `0x16` | `KEY_VIDEO` | |
| Configurações | `0x54` | `KEY_SETUP` | |
| Mouse | `0x47` | `KEY_PROG2` | sem função padrão; livre para mapear |
| "E" | `0x19` | `KEY_PROG3` | sem função padrão; livre para mapear |

## Decodificador

O filtro de ruído é o que faz o controle funcionar: sem ele, só cerca de um terço dos apertos era reconhecido.

| Parâmetro | Valor | Efeito |
|---|---|---|
| `GLITCH_PULSE_US` | 400 µs | pulso mais curto vira espaço (os do NEC têm 560 µs) |
| `GLITCH_SPACE_US` | 200 µs | espaço mais curto entre dois pulsos é absorvido |
| `GAP_US` | 15000 µs | espaço (ou `timeout` do lirc) que encerra um bloco e dispara a decodificação |
| Líder NEC | pulso 8000–10000 µs + espaço 3800–5200 µs | início de quadro; espaço 1900–2600 µs = repetição |
| Bits | espaço 300–800 µs = 0, 1300–2000 µs = 1 | 32 bits, LSB primeiro; exige `cmd ^ ~cmd == 0xFF` |
| `RELEASE_MS` | 200 ms | solta a tecla se não chegar repetição nesse tempo |
| `RELEASE_HOME_MS` | 700 ms | o mesmo, só para o Home, que precisa ficar segurado por 3 s |
| `REPEAT_DELAY_MS` | 400 ms | segurando a tecla, só depois disso as repetições NEC (~108 ms) viram eventos `value 2` |

O programa confere se `/dev/lirc0` está no modo MODE2; os decodificadores do kernel ficam desligados, mas o
lirc bruto continua ativo. Códigos de outro endereço, ou fora do mapa, vão para o journal como
`código desconhecido: endereço 0x.... cmd 0x..` e são ignorados.

O logind trata o `nec-2g4-remote` como botão de energia (regra udev `power-switch` para qualquer
`ID_INPUT_KEY`). A espera de 5 s depende de a tecla continuar pressionada: se duas repetições seguidas se
perderem (mais de 200 ms sem sinal), a tecla é solta e o aparelho não desliga — falha para o lado seguro.

## Operação (como root no aparelho)

| Tarefa | Comando |
|---|---|
| Estado do serviço | `systemctl status nec-remote` |
| Ver códigos novos ao vivo | `journalctl -u nec-remote -f` (aperte as teclas; aparece `código desconhecido … cmd 0x..`) |
| Aplicar mudança no mapa | editar `/etc/nec-remote.keymap` → `systemctl restart nec-remote` |
| Testar as teclas geradas | `evtest` e escolher `nec-2g4-remote` |
| Ver reação do logind ao Power | `journalctl -u systemd-logind -f` (toque curto: `Power key pressed short.`) |
| Capturar pulsos brutos | `systemctl stop nec-remote; ir-ctl -d /dev/lirc0 -r --mode2` |
| Ver protocolos do kernel | `cat /sys/class/rc/rc*/protocols` (esperado no meson-ir: só `[lirc]`) |
| Nomes de teclas válidos | `python3 -c "from evdev import ecodes as e; print([k for k in dir(e) if k.startswith('KEY_')])"` |

Para mapear uma tecla nova: abra o journal, aperte cada tecla 2 vezes numa ordem anotada, com 2 s entre elas,
e associe os códigos pela ordem. Aperte perto do aparelho: numa das capturas o controle passou alguns minutos
sem enviar nada (provavelmente "dormindo" ou longe) e voltou ao normal sozinho.

## Cuidados

- **Não mapeie outra tecla como `KEY_POWER`** nem remova o drop-in do logind: com o padrão
  `HandlePowerKey=poweroff`, um toque desligaria o aparelho.
- **Não reative os decodificadores do kernel** (`ir-keytable -p all`): voltam os códigos falsos.
- **Atualização de kernel ou de DTB** pode trocar o `rcN` ou o `/dev/lircN`. O `ExecStartPre` procura o
  meson-ir pelo nome, mas o programa usa `/dev/lirc0`; se mudar, ajuste `NEC_LIRC` na unidade.
- **Um toque no Power longe do aparelho** pode chegar sem as repetições: isso só impede o desligamento, nunca
  o provoca.

## Home segurado: voltar ao menu

Segurar o **Home por 3 s** fecha o que estiver aberto (Kodi, YouTube, Nuvio, RetroArch ou jogo nativo) e volta ao
menu, como o botão Xbox segurado no controle. Quem faz isso é o mesmo `btv9-hold-exit`
(`btv9-hold-exit.service`, compilado de `build/daemons/btv9-hold-exit.c`), que monitora o teclado virtual `nec-2g4-remote` além dos controles via `inotify`: o `KEY_HOMEPAGE` tem de
ficar pressionado por `REMOTE_HOLD_MS` (3 s). O toque curto continua chegando aos programas (no Kodi, vai para a
tela inicial dele).

Com o [launcher](12-launcher.md), o Home segurado sempre leva à tela inicial, no primeiro item, mesmo que o jogo tenha sido
aberto pela página **Mais** ou que ela esteja na tela. O `btv9-hold-exit` avisa o launcher criando `/run/btv9-launcher/inicio`.

O ruído engole repetições seguidas: numa gravação, houve falhas de até 0,3 s a cada 1 ou 2 s de tecla segurada. Por isso o Home
só é dado como solto depois de 700 ms sem sinal.

## No menu

O [launcher](12-launcher.md) lê as teclas direto do Linux (setas, OK, Voltar e Menu) e não precisa de configuração.

O ES só usa o teclado se houver uma entrada `Keyboard` no `~/.emulationstation/es_input.cfg` (a função de
mapeamento padrão existe no código, mas nunca é chamada). O `es_input.cfg` do repositório já traz:

| Tecla no controle | Função no ES | Código SDL (`id`) |
|---|---|---|
| ↑ ↓ ← → | navegar | `1073741906` `1073741905` `1073741904` `1073741903` |
| OK | `a` (selecionar) | `13` (Return) |
| Voltar | `b` (voltar) | `1073742094` (AC_BACK) |
| Menu | `start` (menu principal) | `1073741942` (MENU) |

O `id` é o keycode do SDL (`SDL_SCANCODE_* | 1<<30` nas teclas especiais). `KEY_TV`, `KEY_VIDEO` e `KEY_SETUP`
não têm equivalente no SDL 2 (`scancodes_linux.h`) e nunca chegam ao ES; Home (`AC_HOME`, `1073742093`) chega,
mas está livre. Edite o arquivo com o ES parado.

## Pendências

- Kodi: conferir o que fazem `KEY_TV`, `KEY_VIDEO`, `KEY_SETUP`, `KEY_PROG2` e `KEY_PROG3`; se preciso, criar
  um keymap em `~/.kodi/userdata/keymaps/`.
