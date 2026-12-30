#!/bin/bash
# first.sh [new]: new = снять свежую копию всех сохранений перед тестом; без слова = первое должно совпасть с этой копией (иначе код 1). Владелец играет сам: старую копию поверх нового сохранения не класть
T=$(readlink -f "$(dirname "$0")/.."); SV=$(find ${ACB_PREFIX:-$HOME/.local/share/Steam/steamapps/compatdata/48190/pfx}/drive_c/users/steamuser/"Saved Games" -name SAVES -type d)
[ "$1" = new ] && { d=$T/saves-pretest-$(date +%m%d-%H%M%S); mkdir $d && cp -rp "$SV" $d/ && ln -sfn $d $T/saves-pretest && echo "копия $d"; exit; }
cmp -s "$SV/ACBROTHERHOODSAVEGAME0.SAV" "$T/saves-pretest/SAVES/ACBROTHERHOODSAVEGAME0.SAV" && echo "первое сохранение цело" || { echo "ПЕРВОЕ СОХРАНЕНИЕ ИЗМЕНИЛОСЬ"; exit 1; }
