#!/bin/bash
# lab.sh НОМЕР ЗНАЧЕНИЕ : переключить слой в отладочном модуле (walkbuild_lab.sh) на ходу; lab.sh 0 0 — всё как в сборке. 53 — своё небо выкл., 60 — небо четвертями выкл.
G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; for i in $(seq 63); do [ $i = $1 ] && printf "$2 " || printf '0 '; done > "$G/lab.txt.new"; mv "$G/lab.txt.new" "$G/lab.txt"
