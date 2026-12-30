#!/bin/bash
# dump1.sh имя — один слепок кадра, когда игрок в мире (в журнале есть пряди и меню закрыто). Ждёт сам.
S=${S:-${ACB_TMP:-/tmp/acb-lab}}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; L="$G/gfx_log.txt"
until grep -aq "^пряди: пиксельный" "$L"; do pgrep -x ACBSP.exe >/dev/null || { echo "игра закрыта"; exit 1; }; sleep 2; done; sleep ${2:-12}
for k in 1 2 3 4 5 6; do n0=$(grep -ac "^=== кадр" "$L"); touch "$G/gfx_dump"; for i in $(seq 20); do sleep .3; [ $(grep -ac "^=== кадр" "$L") -gt $n0 ] && break; done; sleep .7; n=$(tac "$L" | sed '/^=== кадр/q' | grep -ac "^draw"); [ $n -gt 600 ] && { cp "$L" $S/$1.txt; bash $S/shot.sh $1; echo "слепок $1: вызовов $n"; exit; }; sleep 15; done; echo "только меню"
