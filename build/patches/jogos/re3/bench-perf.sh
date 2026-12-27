#!/bin/bash
# Run on the BTV9 as root. Each argument is:
# label:height:LOD:governor:seconds[:carDensity:pedDensity:binary:copy:weather:opaque:kmsHeight:vsync:mode:scene]
set -euo pipefail
root=/tmp/btv9-re3-perf
assets=/media/JOGOS/nativos/re3
gpu=/sys/class/devfreq/d00c0000.gpu
mkdir -p "$root"
chmod 755 "$root"
exec 9>"$root/bench.lock"
flock -n 9 || { echo 'Já há um benchmark em execução.' >&2; exit 1; }
menu=   # o que está na tela: EmulationStation ou launcher
for m in emulationstation btv9-launcher; do if systemctl is-active --quiet "$m"; then menu=$m; fi; done
original_gpu=$(cat "$gpu/governor")
game=
monitor=
cleanup() {
    if [[ -n $monitor ]]; then
        kill "$monitor" 2>/dev/null || true
        wait "$monitor" 2>/dev/null || true
    fi
    if [[ -n $game ]]; then
        kill "$game" 2>/dev/null || true
        wait "$game" 2>/dev/null || true
    fi
    if [[ $(cat "$gpu/governor") != "$original_gpu" ]]; then
        printf '%s\n' "$original_gpu" > "$gpu/governor"
    fi
    if [[ -n $menu ]]; then systemctl start "$menu"; fi
}
trap cleanup EXIT
trap 'exit 130' HUP INT TERM
if pgrep -x 're3|re3.bench|re3.arena|re3.perf|re3.kms|re3.city|retroarch' >/dev/null; then
    echo 'Há um jogo em execução; teste cancelado.' >&2
    exit 1
fi
if [[ -n $menu ]]; then systemctl stop "$menu"; fi
for spec in "$@"; do
    IFS=: read -r label height lod governor duration car ped binary copy weather opaque kms vsync mode scene <<< "$spec"
    governor=${governor:-simple_ondemand}
    printf '%s\n' "$original_gpu" > "$gpu/governor"
    for ((i=0; i<70; i++)); do
        (($(cat /sys/class/thermal/thermal_zone0/temp) <= 69000)) && break
        sleep 1
    done
    if (($(cat /sys/class/thermal/thermal_zone0/temp) > 76000)); then
        printf 'Pausa térmica antes de %s.\n' "$label" >&2
        exit 1
    fi
    dir=$(mktemp -d "$root/$label.XXXXXX")
    for item in "$assets"/*; do
        case ${item##*/} in re3.ini|userfiles) continue ;; esac
        ln -s "$item" "$dir/"
    done
    mkdir "$dir/userfiles"
    sed_args=(
        -e "s/^DrawDistance=.*/DrawDistance=$lod/"
        -e "s/^CarDensity=.*/CarDensity=${car:-1.0}/"
        -e "s/^VSync=.*/VSync=${vsync:-0}/"
        -e "s/^PedDensity=.*/PedDensity=${ped:-1.0}/"
    )
    [[ -n ${BTV9_FRAME_LIMITER:-} ]] && sed_args+=(-e "s/^FrameLimiter=.*/FrameLimiter=$BTV9_FRAME_LIMITER/")
    sed "${sed_args[@]}" "$assets/re3.ini" > "$dir/re3.ini"
    chown user:user "$dir" "$dir/userfiles" "$dir/re3.ini"
    printf '%s\n' "$governor" > "$gpu/governor"
    cd "$dir"
    printf 'Início %s | %sp LOD %s GPU %s temp %s m°C | %s\n' "$label" "$height" "$lod" "$governor" "$(cat /sys/class/thermal/thermal_zone0/temp)" "$dir"
    cat "$gpu/trans_stat" > gpu-antes.txt
    preload=/opt/btv9/btv9-opaque.so
    [[ $opaque == off ]] && preload=
    mesa_dir=${BTV9_MESA_DIR:-/opt/btv9/mesa}
    library_path=$mesa_dir
    if [[ -n $kms ]]; then
        sdl2_dir=${BTV9_SDL2_DIR:-/opt/btv9/sdl2}
        [[ -d $sdl2_dir ]] || sdl2_dir=/tmp/btv9-re3-perf/sdl2
        library_path="$library_path:$sdl2_dir"
    fi
    extra_env=()
    [[ $copy == always ]] && extra_env+=(BTV9_BENCH_COPY_ALWAYS=1)
    [[ -n ${BTV9_ARENA:-} ]] && extra_env+=(BTV9_ARENA="$BTV9_ARENA")
    [[ -n ${mode:-${BTV9_BENCH_MODE:-}} ]] && extra_env+=(BTV9_BENCH_MODE="${mode:-$BTV9_BENCH_MODE}")
    [[ -n ${scene:-${BTV9_BENCH_SCENE:-}} ]] && extra_env+=(BTV9_BENCH_SCENE="${scene:-$BTV9_BENCH_SCENE}")
    [[ -n ${BTV9_BENCH_SNAP_DIR:-} ]] && extra_env+=(BTV9_BENCH_SNAP_DIR="$BTV9_BENCH_SNAP_DIR")
    t_start=$(date +%s)
    timeout -k 5s "$((duration+75))s" runuser -u user -- env -u XDG_RUNTIME_DIR HOME=/home/user \
        LD_PRELOAD="$preload" LD_LIBRARY_PATH="$library_path" GBM_BACKENDS_PATH="$mesa_dir/gbm" \
        BTV9_ALTURA="$height" BTV9_BENCH="$duration" BTV9_BENCH_OUT="$dir/result.txt" \
        BTV9_KMS_HEIGHT="$kms" BTV9_BENCH_WEATHER="$weather" "${extra_env[@]}" \
        stdbuf -oL "${binary:-/opt/btv9/re3/re3}" > game.log 2>&1 &
    game=$!
    (
        echo 'unix_s temp_mC cpu_kHz gpu_Hz cpu_cooling gpu_cooling'
        while kill -0 "$game" 2>/dev/null; do
            printf '%s %s %s %s %s %s\n' "$(date +%s)" "$(< /sys/class/thermal/thermal_zone0/temp)" \
                "$(< /sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq)" "$(< "$gpu/cur_freq")" \
                "$(< /sys/class/thermal/cooling_device0/cur_state)" "$(< /sys/class/thermal/cooling_device1/cur_state)"
            sleep 2
        done
    ) > temperatura.txt &
    monitor=$!
    # Legacy binaries stop at the title menu; fast-start binaries jump directly to GS_INIT_PLAYING_GAME.
    needs_menu_keys=0
    for ((i=0; i<50; i++)); do
        if grep -q 'gGameState = GS_INIT_PLAYING_GAME;' game.log; then
            break
        fi
        if grep -q 'gGameState = GS_FRONTEND;' game.log; then
            needs_menu_keys=1
            break
        fi
        kill -0 "$game" 2>/dev/null || break
        sleep 0.5
    done
    if ((needs_menu_keys)) && kill -0 "$game" 2>/dev/null; then
        python3 - <<'PYKEY'
from time import sleep
from evdev import UInput, ecodes

with UInput({ecodes.EV_KEY: [ecodes.KEY_ENTER]}, name="btv9-bench-keyboard") as keyboard:
    sleep(1.0)
    for delay in (2.5, 0.0):
        keyboard.write(ecodes.EV_KEY, ecodes.KEY_ENTER, 1)
        keyboard.syn()
        sleep(0.08)
        keyboard.write(ecodes.EV_KEY, ecodes.KEY_ENTER, 0)
        keyboard.syn()
        sleep(delay)
PYKEY
    fi
    if ! wait "$game"; then tail -20 game.log; fi
    game=
    wait "$monitor"
    monitor=
    t_elapsed=$(( $(date +%s) - t_start ))
    cat "$gpu/trans_stat" > gpu-depois.txt
    printf 'Fim %s | %ss total | temp %s m°C | ' "$label" "$t_elapsed" "$(cat /sys/class/thermal/thermal_zone0/temp)"
    if [[ -s result.txt ]]; then cat result.txt; else printf 'sem resultado\n'; fi
done
