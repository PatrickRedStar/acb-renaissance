#!/bin/bash
# Прослойка, прогрев и модуль вместе, как в игре. layertest.sh [имя] — итог и расход адресов.
cd "$(dirname "$0")"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; n=${1:-warm}; shift; (bash vm.sh 24 > $S/vm_$n.txt &)
LAYER=${M:-gfx_c8.dll} WD=err+all,fixme-all KEYB=${KEYB:-0xec6ba7f2} bash strandtest.sh -DFRAMES=900 -DHOLD=8000 "$@" | grep -vE "сцены|показан|шар "; grep -aE "КОД|wassert" $S/hls.log
grep -aE "прогрев|модуль|HD-пар|пряди|ошибка|кадр" $S/dts/gfx_log.txt | head -14; echo "память: $(tr '\n' ' ' < $S/vm_$n.txt)"
