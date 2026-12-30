#!/bin/bash
# scene.sh ИМЯ СЛОЙ : дойти до сцены на крыше и снимать пары «как в сборке» (a) и «слой выключен» (b)
G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; w(){ grep -a 'ГДЕ' "$G/gfx_log.txt" | tail -1; }
for i in $(seq 30); do set -- "$1" "$2" $(w); [ "${6:-0}" -gt 1000 ] 2>/dev/null && break; bash k.sh $1_w key:W:1.5 >/dev/null 2>&1; done; echo "крыша? $(w) $(date +%T)"
for i in 1 2 3 4; do bash lab.sh 0 0; sleep .5; bash shot.sh $1_a$i >/dev/null; bash lab.sh $2 1; sleep .5; bash shot.sh $1_b$i >/dev/null; done; bash lab.sh 0 0; echo "конец $(date +%T)"
