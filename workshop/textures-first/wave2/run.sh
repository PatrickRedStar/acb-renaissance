#!/bin/bash
# run.sh [DIR...]: as ../run.sh, for wave 2. Four at once, one retry, ready maps skipped, stops at a usage limit.
export ROOT=$(dirname "$(readlink -f "$0")"); cd "$ROOT" || exit 1
rm -f LIMIT
one() {
  cd "$ROOT/$1" || exit 0
  for try in 1 2; do
    [ -s new.png ] && exit 0
    [ -e "$ROOT/LIMIT" ] && exit 0
    nice -n19 codex exec --skip-git-repo-check -C "$PWD" -s workspace-write -i old.png - < prompt.txt > run.log 2>&1
    [ -s new.png ] && { echo "$1 ok"; exit 0; }
    tail -n 12 run.log | grep -qiE 'usage limit|rate limit|quota|too many requests' && { touch "$ROOT/LIMIT"; echo "$1 LIMIT"; exit 0; }
  done
  echo "$1 FAILED"
}
export -f one
[ $# -gt 0 ] || set -- c972dd49 6df5b969 2664fb97 4960ae37 7e5df3fd d071d5f2 cd433d35 4bb8b548 3d955f02 8e294ee9 a144a1e6 56fe7441 f5a0c3e0 e67402af a9ad9535 43ef2c29/q0 43ef2c29/q1 43ef2c29/q2 43ef2c29/q3
printf '%s\n' "$@" | xargs -P4 -I{} bash -c 'one {}'
[ ! -e LIMIT ]
