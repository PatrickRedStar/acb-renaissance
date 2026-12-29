#!/usr/bin/env bash
# Entry point inside the private prefix only.
set -euo pipefail
cd /lab
[[ -n ${DISPLAY:-} && ${HOME:-} == /lab/.dxlab/home && -f /lab/.dxlab/pfx/.complete ]] || exit 51
unset WAYLAND_DISPLAY
export WINEPREFIX=/lab/.dxlab/pfx WINEDEBUG=-all
export WINEDLLOVERRIDES='mscoree,mshtml,winemenubuilder.exe=;winebus.sys=d;d3d9=n'
export DXVK_LOG_LEVEL=info DXVK_LOG_PATH=/lab/.dxlab DXVK_CONFIG='d3d9.presentInterval=0;d3d9.maxFrameRate=60'
r=0
/proton/bin/wine "./$1" "${@:2}" </dev/null >.dxlab/program.log || r=$?
printf '%s\n' "$r" > .dxlab/status
exit "$r"
