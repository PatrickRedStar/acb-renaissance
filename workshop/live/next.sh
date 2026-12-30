#!/bin/bash
# next.sh СТАРАЯ НОВАЯ : собрать модуль из репозитория и карты (старые + textures/accepted2), закрыть игру, поставить, запустить, снять ИМЯ=НОВАЯ
set -e; L=$(dirname "$(readlink -f "$0")"); T=$(readlink -f $L/..); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; o=$T/$1 n=$T/$2
rm -rf $n; mkdir -p $n; cp -r --reflink=auto $o/maps $n/maps; cp $T/textures/accepted2/maps/*.tex $n/maps/
(cd $T/.. && nice -n5 python3 tools/next.py --out $n/module 2>/dev/null | tail -1)
[ -z "$HOLDS" ] || (cd $T/.. && nice -n5 python3 next/holds/make.py --holds $T/holds --maps $n/maps --out $n/holds.bin | tail -2)
bash $L/stop.sh; [ -s "$G/gfx_log.txt" ] && cp "$G/gfx_log.txt" $L/log-$1-last.txt; python3 -I $L/unindexed.py $n/maps
bash $L/install.sh $T/.. $o/bundle $T/.. $n
N=${2}_a0 bash $L/world.sh; bash $L/tour.sh $2 cam:1:0:1 cam:1:0:1 cam:1:0:1 cam:1:0:1; bash $L/tour.sh ${2}b st:0:1:1.5 st:0:1:1.5 cam:-1:0:.7 cam:0:.6:.5; bash $L/tour.sh ${2}c cam:-1:0:.5 st:0:1:2 st:0:1:2.5 cam:1:0:.8
bash $L/first.sh; cp "$G/gfx_log.txt" $L/log-$2.txt; echo ГОТОВО $2
