#!/bin/bash
# bushbench.sh [флаги] — куст на стенде -> S/bush.jpg (слева было, справа стало)
S=${ACB_TMP:-/tmp/acb-lab}; cd "$(dirname "$0")"; D=$S/dts; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; mkdir -p $D/gfx_hd; cp ../plants/${BIN:-bush}.bin $D/bush.bin; cp "$G"/gfx_sh/{6cf6bf8f,9651d338,4d76bef0,7e5d0e14,e1d74710,fa27e997}.vs $D/; cp -u ../gfx/hd/{35783006,df55fd95}.tex $D/gfx_hd/
timeout 40 bash strandtest.sh -DBUSHT -DDIST=6.f -DFS=.8f -DFRAMES=60 "$@" 2>&1 | grep -E "error|куст|дожили|провал|нет "; mv $S/strand_test.jpg $S/bush.jpg
