#!/bin/bash
# Сжать -> собрать 28 архивов -> сверить с оригиналом -> поставить. Любая ошибка останавливает всё до установки.
set -eo pipefail
L=$(ls backup_brotherhood/*.forge | xargs -n1 basename); n=$(echo "$L" | wc -l)
python3 ai_textures/build_v3.py "$@" | tail -1
echo "$L" | xargs -P 4 -n 1 python3 ai_textures/patch_v3.py > ai_textures/work_v3/patch.txt
echo "$L" | xargs -P 6 -n 1 python3 ai_textures/verify_v3.py > ai_textures/work_v3/verify.txt
[ "$(grep -c ВЕРНО ai_textures/work_v3/verify.txt)" = "$n" ]; echo "сверено $n"
