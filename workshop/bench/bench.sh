#!/usr/bin/env bash
# Run lab programs on another Linux machine with a GPU, over ssh, so that the player's PC stays free.
# bench.sh 'stone.exe' 'stencil.exe 1 0' ...   (one quoted command per test)
# ACB_BENCH_HOST  ssh name of the machine (required)
# ACB_BENCH_DIR   absolute folder there for the lab, owned by a normal user (required)
# ACB_BENCH_STEAM Steam folder there with Proton Experimental and SteamLinuxRuntime_4 (default: ~/.local/share/Steam of that user)
# ACB_BENCH_EXEC  optional prefix that enters a container as that user, without shell quotes in it
# ACB_BENCH_PAUSE, ACB_BENCH_RESUME  optional commands on the machine: free the GPU before the batch, give it back afterwards
# Stops at the first amdgpu fault in the kernel log. Reports and synthetic frames land in results/.
set -euo pipefail
B="$(cd -- "$(dirname -- "$0")" && pwd -P)"; X=${ACB_BENCH_EXEC:-}
(( $# )) || { echo "Usage: bench.sh 'program.exe args' ..." >&2; exit 64; }
H=${ACB_BENCH_HOST:?ssh name of the bench machine}; G=${ACB_BENCH_DIR:?absolute lab folder on the bench machine}
[[ $G =~ ^/[A-Za-z0-9_./-]+$ ]] || { echo 'ACB_BENCH_DIR: absolute path without spaces' >&2; exit 64; }
for j in "$@"; do [[ $j =~ ^[a-z0-9_]+\.exe(\ [a-zA-Z0-9_.-]+)*$ ]] || { echo "Bad test: $j" >&2; exit 64; }; done
S=(ssh -o BatchMode=yes "$H")
# A client that died leaves its batch running on the bench: wait for that too, or both measurements are worthless.
"${S[@]}" "for i in \$(seq 360); do $X pgrep -f '[b]ash .*/run-guest[.]sh ' >/dev/null || exit 0; sleep 5; done; echo 'Another batch still runs' >&2; exit 75"
# A new lab, but the private Wine prefix in .dxlab stays.
"${S[@]}" "$X bash -s" <<R
set -e; umask 077; mkdir -p $G; cd $G; rm -rf lab.old
if [ -d lab/.dxlab ]; then mv lab lab.old; mkdir lab; mv lab.old/.dxlab lab/; rm -rf lab.old; fi
R
tar -C "$B" -cz run-guest.sh lab | "${S[@]}" "$X tar -C $G -xz --no-same-owner"
rc=0
{ printf 'jobs=('; printf '%q ' "$@"; printf ')\nG=%q\nX=%q\nSTEAM=%q\nPAUSE=%q\nRESUME=%q\n' "$G" "$X" "${ACB_BENCH_STEAM:-}" "${ACB_BENCH_PAUSE:-}" "${ACB_BENCH_RESUME:-}"; cat <<'R'
    # The log lives on the bench, so a dropped connection cannot kill this script before RESUME.
    log=$(mktemp)
    main() {
        since=$(date +%s)
        fault() { journalctl -k --since "@$since" --no-pager 2>/dev/null | grep -iE 'amdgpu.*(timeout|reset|hang|fault|wedged|error|fail)|ring .* timeout|GPU recovery'; }
        [[ -z $RESUME ]] || trap 'bash -c "$RESUME"' EXIT
        [[ -z $PAUSE ]] || bash -c "$PAUSE"
        $X env ACB_BENCH_STEAM="$STEAM" bash "$G/run-guest.sh" "${jobs[@]}" </dev/null & job=$!
        while kill -0 $job 2>/dev/null; do
            if fault; then echo 'GPU FAULT, stopping'; $X pkill -TERM -f "^timeout -k 4s 1200s $G/slr"; wait $job; return 1; fi
            sleep 2
        done
        wait $job; r=$?; echo "batch exit $r"
        if fault; then echo 'GPU FAULT'; return 1; fi
        return $r
    }
    ( main ) >"$log" 2>&1; r=$?
    cat "$log"; rm -f "$log"; exit $r
R
} | "${S[@]}" bash -s || rc=$?
mkdir -p "$B/results"
"${S[@]}" "$X bash -s" <<R | tar -C "$B/results" -xz || :
cd $G/lab && tar -cz --ignore-failed-read *-test.txt stencil-*.txt stencil-*.ppm flame-*.txt layers-*.txt attach-*.txt rome-*.txt rome-*.ppm *-trace.bin .dxlab/status .dxlab/*.log 2>/dev/null
R
exit $rc
