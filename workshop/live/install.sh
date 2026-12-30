#!/bin/bash
# install.sh СТАРЫЙ_РЕПО СТАРЫЙ_НАБОР РЕПО СБОРКА : собрать набор из СБОРКА/{maps,module} и поставить вместо старого. Игра должна быть закрыта.
# СТАРЫЙ_НАБОР "-": снимать нечего. ACB_BASE: прежний набор bundle.py, поверх которого лягут карты; без него в наборе только СБОРКА/maps
set -e; T=$(readlink -f "$(dirname "$0")/.."); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; or=$1 ob=$2 r=$3 b=$4
pgrep -x ACBSP.exe >/dev/null && { echo "игра открыта"; exit 1; }
[ -f $T/proxy/dist/d3d9.dll ] || python3 -B $r/tools/overlay_proxy.py --out $T/proxy
[ -n "$ACB_BASE" ] || { ACB_BASE=$T/base-empty; mkdir -p $ACB_BASE/gfx_r01; echo '{"schema":1,"files":{}}' > $ACB_BASE/pack.json; }
rm -rf $b/bundle; python3 -B $r/tools/redraw/bundle.py --base "$ACB_BASE" --maps $b/maps --game "$G" --build $b/module/dist --proxy $T/proxy/dist --out $b/bundle $([ -f $b/holds.bin ] && echo --holds $b/holds.bin)
cp $b/module/dist/* $r/dist/      # overlay_trial.py сверяет набор с dist/ репозитория; после опыта: git checkout dist
[ "$ob" = - ] || (cd $or && python3 -B tools/overlay_trial.py --game "$G" --bundle $ob undo)
(cd $r && python3 -B tools/overlay_trial.py --game "$G" --bundle $b/bundle enable && python3 -B tools/overlay_trial.py --game "$G" --bundle $b/bundle status)
