#!/usr/bin/env bash
# Environment of tests/launch.sh. Runs every line of .dxlab/jobs in one runtime container (its set-up takes a minute).
set -uo pipefail
cd /lab
[[ -n ${DISPLAY:-} && ${HOME:-} == /lab/.dxlab/home && -f /lab/.dxlab/pfx/.complete ]] || exit 51
if [[ ${1:-} != --inside ]]; then
    unset WAYLAND_DISPLAY
    exec /slr/run --filesystem=/lab --filesystem=/proton -- bash /lab/launch-guest.sh --inside
fi
export WINEPREFIX=/lab/.dxlab/pfx WINEDEBUG=-all
export WINEDLLOVERRIDES='mscoree,mshtml,winemenubuilder.exe=;winebus.sys=d;d3d9=n'
export DXVK_LOG_LEVEL=info DXVK_LOG_PATH=/lab/.dxlab DXVK_CONFIG='d3d9.presentInterval=0;d3d9.maxFrameRate=60'
while read -ra a; do
    r=0
    [[ ${a[0]} != rome*.exe ]] || export DXVK_CONFIG='d3d9.presentInterval=0'   # no limiter: it measures GPU time
    export WINEDEBUG=-all; t=150; case ${a[2]:-} in citysoak*h*) t=700; export WINEDEBUG=warn+heap;; citysoak*) t=700;; esac    # h: freed memory is overwritten
    timeout -k 5 $t /proton/bin/wine "./${a[0]}" "${a[@]:1}" </dev/null 2>.dxlab/stderr.txt >".dxlab/${a[0]%.exe}${a[1]:+-${a[1]}}.log" || r=$?
    [[ ! -f acbw-mesh.bin ]] || mv -f acbw-mesh.bin "${a[0]%.exe}-trace.bin"   # the next program must start its own
    echo "$r ${a[*]}" >> .dxlab/status
    [[ $r != 124 && $r != 137 ]] || break     # a hang may be the GPU: stop here
done < .dxlab/jobs
