#!/bin/bash
# Ставит собранные архивы Brotherhood; у каждого сначала сверяет бэкап с файлом игры.
set -e
B="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"
if pgrep -f 'ACBSP.exe|ACBMP.exe' >/dev/null; then echo "ИГРА ЗАПУЩЕНА"; exit 1; fi
for p in ai_textures/work_acb/forge_v2/*.forge; do
  n=$(basename "$p"); cmp "$B/$n" "backup_brotherhood/$n"
  cp --reflink=auto "$p" "$B/$n.new"; cmp "$p" "$B/$n.new"; chmod 755 "$B/$n.new"; mv "$B/$n.new" "$B/$n"
done
echo "установлено: $(ls ai_textures/work_acb/forge_v2/*.forge | wc -l)"
