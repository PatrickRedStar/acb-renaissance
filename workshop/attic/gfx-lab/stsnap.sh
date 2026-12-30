#!/bin/bash
# stsnap.sh ИМЯ — все слои одного кадра (модуль с -DAOAB) -> S/st/ИМЯ/*.raw. Управление не трогает
S=${S:-${ACB_TMP:-/tmp/acb-lab}}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; rm -f "$G"/st_?.raw; : > "$G/st_snap"; for i in $(seq 40); do sleep .1; [ "$(stat -c %s "$G/st_f.raw" 2>/dev/null)" = 14745600 ] && break; done; rm -f "$G/st_snap"; mkdir -p $S/st/$1; mv "$G"/st_?.raw $S/st/$1/ && ls $S/st/$1 | tr '\n' ' '
