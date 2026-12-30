#!/bin/bash
# wallbench.sh [флаги] — кладка на стенде -> S/wall.jpg: слева как было, справа с рельефом
S=${ACB_TMP:-/tmp/acb-lab}; cd "$(dirname "$0")"; mkdir -p $S/dts/gfx_hd; for k in c9af77f2 a131531d e67402af 921aed1b; do cp -u ../gfx/hd/$k.tex $S/dts/gfx_hd/; [ -f ../gfx/hd/w_$k.tex ] && cp -u ../gfx/hd/w_$k.tex $S/dts/gfx_hd/; done
timeout 30 bash strandtest.sh "-DWALLT=0xc9af77f2,0xa131531d" "-DWALLT2=0xe67402af,0x921aed1b" "$@" 2>&1 | grep -E "error|стены|дожили|нет "; mv $S/strand_test.jpg $S/wall.jpg
