#!/bin/bash
# world.sh [сек]: вернуть исходное второе сохранение, запустить игру и загрузить его; первое не выбирается никогда (сверка картинки)
L=$(dirname "$(readlink -f "$0")"); T=$L/..; B=$(ls -d $T/saves-backup-* | head -1)
SV=$(find ${ACB_PREFIX:-$HOME/.local/share/Steam/steamapps/compatdata/48190/pfx}/drive_c/users/steamuser/"Saved Games" -name SAVES -type d)
pgrep -x ACBSP.exe >/dev/null && { echo "уже запущена"; exit 1; }
cp "$B/SAVES/ACBROTHERHOODSAVEGAME1.SAV" "$SV/ACBROTHERHOODSAVEGAME1.SAV" && chmod u+w "$SV/ACBROTHERHOODSAVEGAME1.SAV"
for r in 1 2; do timeout 100 bash $L/start.sh | tail -1; pgrep -x ACBSP.exe >/dev/null && break; done
bash $L/k.sh w1 key:ENTER wait:5 key:ENTER wait:3 key:DOWN wait:2
python3 -I - $L/shots/w1.jpg $L/shots/m3.jpg <<'P' || { echo "не тот пункт меню, не загружаю"; exit 1; }
import sys; from PIL import Image, ImageChops, ImageStat
a,b=[Image.open(p).convert('L').crop((772,315,1155,470)) for p in sys.argv[1:]]; d=ImageStat.Stat(ImageChops.difference(a,b)).mean[0]
a,b=[Image.open(p).convert('L').crop((306,480,540,570)) for p in sys.argv[1:]]; e=ImageStat.Stat(ImageChops.difference(a,b)).mean[0]
print('сверка %.1f %.1f'%(d,e)); sys.exit(e>9)
P
bash $L/k.sh ${N:-a0} key:ENTER wait:${1:-30}
