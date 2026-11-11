# Funções comuns aos scripts de compilação (incluído com ". common.sh").
# Variáveis de ambiente:
#   BTV9_HOST  endereço do aparelho para --deploy (ex.: root@192.168.0.50). Login por chave SSH.
#   BTV9_WORK  pasta de trabalho com fontes e resultados (padrão: work/ na raiz do repositório)
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORK="${BTV9_WORK:-$(cd "$HERE/.." && pwd)/work}"
mkdir -p "$WORK/src" "$WORK/build"

# uma conexão SSH reaproveitada por 4 h (evita pedir a chave a cada comando)
SSHOPTS=(-o ConnectTimeout=8 -o ControlMaster=auto -o ControlPath="$HOME/.ssh/cm-%C" -o ControlPersist=4h -o ServerAliveInterval=30)
need_box() { [ -n "${BTV9_HOST:-}" ] || { echo "Defina BTV9_HOST (ex.: export BTV9_HOST=root@192.168.0.50)"; exit 1; }; }
ssh_box() { need_box; ssh "${SSHOPTS[@]}" "$BTV9_HOST" "$@" < /dev/null; }
scp_box() { scp "${SSHOPTS[@]}" "$@" < /dev/null; }

# Docker com Linux ARM64. Mac Apple Silicon: Colima. PC x86: Docker + emulação (docker run --privileged --rm tonistiigi/binfmt --install arm64), bem mais lento.
need_docker() {
  if command -v colima >/dev/null && ! colima status >/dev/null 2>&1; then colima start; fi
  docker image inspect btv9-build >/dev/null 2>&1 || docker build --platform linux/arm64 -t btv9-build "$HERE/docker"
}
run_build() { docker run --platform linux/arm64 --rm -v "$WORK:/work" "$@"; }
