#!/bin/bash
# wetwatch.sh СЕК ИМЯ [ДМ] — снять экран, когда рядом лужа (модуль с -DAOAB пишет расстояние); управление не трогает
S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; e=$((SECONDS+$1)); while [ $SECONDS -lt $e ]; do s0=$(stat -c %s "$G/gfx_log.txt"); sleep .6; r=$(tail -c +$s0 "$G/gfx_log.txt" | grep -aoE "ближняя [0-9]+" | tail -1 | cut -d' ' -f2); if [ -n "$r" ] && [ "$r" -lt "${3:-160}" ]; then bash "$(dirname "$0")/aosnap.sh" "$2" | tail -1; echo "снято, до лужи $r дм"; exit 0; fi; done; echo "луж рядом не было"
