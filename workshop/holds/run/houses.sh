# houses.sh LIST TAG
cd $(dirname $0)/..; for q in "668R 3593734977" "6612R 221955107" "668M 1767145387" "6612M 1767145461"; do set -- $q $1 $2; echo "== $1"; WHY=1 taskset -c 12-15 nice -n19 python3 -B view.py $LIST ../build10/maps run/v_$1.png $2 | grep 'strongest\|weaker [0-9a-f]\{8\}\|below inst\|rror'; done
