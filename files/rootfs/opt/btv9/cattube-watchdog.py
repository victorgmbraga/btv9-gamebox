#!/usr/bin/python3 -I
"""BTV9: fecha o player do CatTube quando o decodificador de vídeo para de responder.

O meson-vdec às vezes não entrega mais quadros. O mpv fica então esperando em /dev/video0, sem limite de tempo, com a
thread principal parada: o controle não responde e a tela fica preta. Só esse estado conta: a thread principal em
ppoll, sem timeout, sobre o decodificador, sem nenhuma troca de contexto durante LIMITE_S. Vídeo pausado ou esperando
a rede não fica assim. Ao fechar o mpv, o CatTube volta sozinho para a tela de navegação.
"""
import os, signal, struct, sys, time

DECODIFICADOR = os.environ.get("BTV9_WD_DEV", "/dev/video0")
LIMITE_S = float(os.environ.get("BTV9_WD_LIMITE", "8"))
INTERVALO_S = 2
ESPERA_TERM_S = 3
PPOLL_ARM64 = 73


def log(*a):
    print(*a, file=sys.stderr, flush=True)


def players():
    for nome in os.listdir("/proc"):
        if nome.isdigit():
            try:
                with open(f"/proc/{nome}/comm") as f:
                    if f.read().strip() == "mpv":
                        yield int(nome)
            except OSError:
                pass


def trocas(pid):
    with open(f"/proc/{pid}/task/{pid}/status") as f:
        return tuple(l.split()[1] for l in f if l.endswith("ctxt_switches\n") or "ctxt_switches:" in l)


def esperando_decodificador(pid):
    """A thread principal está em ppoll sem timeout sobre o decodificador?"""
    with open(f"/proc/{pid}/task/{pid}/syscall") as f:
        c = f.read().split()
    if len(c) < 5 or not c[0].isdigit() or int(c[0]) != PPOLL_ARM64 or int(c[3], 16) != 0:
        return False
    fds, n = int(c[1], 16), int(c[2], 16)
    if not 0 < n <= 16:
        return False
    with open(f"/proc/{pid}/mem", "rb", 0) as m:
        m.seek(fds)
        dados = m.read(8 * n)
    for i in range(n):
        fd = struct.unpack_from("i", dados, 8 * i)[0]
        try:
            if os.readlink(f"/proc/{pid}/fd/{fd}") == DECODIFICADOR:
                return True
        except OSError:
            pass
    return False


def fechar(pid):
    os.kill(pid, signal.SIGTERM)
    fim = time.monotonic() + ESPERA_TERM_S
    while time.monotonic() < fim:
        time.sleep(0.2)
        if not os.path.exists(f"/proc/{pid}"):
            return "fechado"
    os.kill(pid, signal.SIGKILL)
    return "fechado à força"


def main():
    parados = {}  # pid -> (trocas de contexto, desde quando)
    while True:
        agora = time.monotonic()
        vistos = {}
        for pid in players():
            try:
                if not esperando_decodificador(pid):
                    continue
                t = trocas(pid)
                anterior = parados.get(pid)
                desde = anterior[1] if anterior and anterior[0] == t else agora
                vistos[pid] = (t, desde)
                if agora - desde >= LIMITE_S:
                    log(f"player {pid} parado no decodificador há {agora - desde:.0f} s: {fechar(pid)}")
                    vistos.pop(pid)
            except (OSError, ValueError, struct.error):
                pass  # o processo terminou no meio da leitura
        parados = vistos
        time.sleep(INTERVALO_S)


if __name__ == "__main__":
    main()
