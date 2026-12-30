#!/bin/bash
# build.sh [KEY...]: painted maps -> maps/*.tex and lit/*.jpg (old above, new below). CPU only, nothing is installed.
A=$(dirname "$(readlink -f "$0")"); T=$(dirname "$A"); cd "$A" || exit 1
G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/gfx_hd"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
mkdir -p old maps lit; ln -sfn "$T/.." repo   # lit.py reads repo/, old/ and maps/ from the current folder
# key normal options; "flat_" = the game has no normal map here
LIST='a272e01f flat_a272e01f --depth 0 --atlas --tone .4 --layout .5
a81d52d0 58cfcca4 --depth 5 --layout .3
019539dd bfd9f6bb --depth 7
8cf6cf8c f56101c5 --depth 8
e8a3f3e4 efd0a900 --depth 1 --atlas --layout .1
41d2a220 022b08f8 --depth 6 --layout .3
2d4910e7 flat_2d4910e7 --depth 0 --atlas --layout .5
839bd90c 2bb98f8c --depth 3 --atlas
9f798707 d8486d16 --depth 6 --atlas --layout .3
25beef0d a4ab8819 --depth 5 --layout .3
0b0e13b5 f24cd70c --depth 8
b662d5f2 d45a6f34 --depth 8 --atlas
f0359df5 64cf99cc --depth 4 --layout .5
a678e728 2b11fa2d --depth 8
7fca880d cfc3e09b --depth 8
fc1f7b74 c3e1033c --depth 8'
bad=0; one() {
  k=$1; n=$2; shift 2
  [ -s $k/new.png ] || { echo "$k not painted"; return 0; }
  for f in $k $n w_$k; do [ -e "$G/$f.tex" ] && cp -u "$G/$f.tex" old/; done
  python3 -IB flat.py old $k $n &&
  nice -n19 python3 -IB repo/tools/redraw/redraw.py --paint $k/new.png --old old --colour $k --normal $n --out maps --tool "$T/pack" "$@" &&
  nice -n19 python3 -IB "$T/lit.py" lit/$k.jpg $k:$n || { echo "$k BUILD FAILED"; return 1; }
  for f in $k $n w_$k; do   # stand-ins go, and the rest must match the game header byte for byte
    if [ ! -e "$G/$f.tex" ]; then rm -f maps/$f.tex
    elif ! cmp -sn20 "$G/$f.tex" maps/$f.tex || [ $(stat -Lc%s "$G/$f.tex") != $(stat -c%s maps/$f.tex) ]; then echo "$f HEADER DIFFERS"; return 1; fi
  done
}
while read -r k n o; do
  [ $# -eq 0 ] || [[ " $* " == *" $k "* ]] || continue
  one $k $n $o || bad=1
done <<< "$LIST"
exit $bad
