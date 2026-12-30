#!/bin/bash
# firebench.sh КЛЮЧ СТОЛБЦОВ СТРОК ЦВЕТ [флаги] — пламя на стенде: сверху игра, снизу своё -> S/fire_b.jpg
S=${ACB_TMP:-/tmp/acb-lab}; cd "$(dirname "$0")"; k=$1 x=$2 y=$3 c=$4; shift 4; mkdir -p $S/dts/gfx_hd; cp -u ../gfx/hd/$k.tex ../gfx/hd/noise_fire.tex $S/dts/gfx_hd/; cp "${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/gfx_sh/${PSH:-ee32c0bc}.ps" $S/dts/fire.ps
timeout 40 bash strandtest.sh -DFIRET=0x$k -DFGX=$x -DFGY=$y -DFCOL=$c "$@" 2>&1 | grep -E "error|огонь|провал|дожили"; mv $S/strand_test.jpg $S/fire_b.jpg
