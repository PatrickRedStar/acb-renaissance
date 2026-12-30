#!/bin/bash
# build.sh СТАРАЯ НОВАЯ : собрать workshop/НОВАЯ (модуль из репозитория, карты СТАРОЙ + готовые карты из textures/, holds.bin) без установки и без игры.
# Самая первая СТАРАЯ: папка, где maps/ = распакованная gfx_r01 выпуска r15 без holds.bin.
set -e -o pipefail; shopt -s nullglob; L=$(dirname "$(readlink -f "$0")"); T=$(readlink -f $L/..); o=$T/$1 n=$T/$2; [ -d $o/maps ] && [ -n "$2" ] && [ "$1" != "$2" ] || { sed -n 2,3p "$0"; exit 1; }
rm -rf $n; mkdir -p $n; cp -rL --reflink=auto $o/maps $n/maps; rm -f $n/maps/holds.bin
for d in accepted/maps accepted2/maps calm/maps fixes/maps alpha/maps alpha/maps_hd audit/maps melt/maps; do f=($T/textures/$d/*.tex); [ ${#f[@]} = 0 ] || { cp "${f[@]}" $n/maps/; echo "$d ${#f[@]}"; }; done      # порядок важен: принятые карты, спокойная проба, точечные исправления
(cd $T/.. && python3 tools/next.py --out $n/module > $n/build.log 2>&1) || { grep -vE "warning|note:" $n/build.log | tail -15; exit 1; }; [ -s $n/module/dist/gfx_roma01.dll ] || { echo "нет модуля"; exit 1; }
G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; [ -f "$G/DataPC_ACR_Rome.forge" ] || { echo "нет архивов игры в ACB_GAME: holds.bin вышел бы неполным"; exit 1; }
(cd $T/.. && python3 next/holds/make.py --holds $T/holds --maps $n/maps --out $n/holds.bin | tail -1)
python3 -I $L/unindexed.py $n/maps; ls $n/maps | wc -l; echo СОБРАНО $2
