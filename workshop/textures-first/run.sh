#!/bin/bash
# run.sh [KEY...]: paint the listed maps, or all 16, most visible first. Four at once, one retry, ready maps are skipped.
# Sends only old.png and prompt.txt of each map. Stops starting new ones when a usage limit is reported.
cd "$(dirname "$(readlink -f "$0")")" || exit 1
rm -f LIMIT
one() {
  cd "$1" || exit 0
  for try in 1 2; do
    [ -s new.png ] && exit 0
    [ -e ../LIMIT ] && exit 0
    nice -n19 codex exec --skip-git-repo-check -C "$PWD" -s workspace-write -i old.png - < prompt.txt > run.log 2>&1
    [ -s new.png ] && { echo "$1 ok"; exit 0; }
    # Only the tail: the prompt itself is echoed at the top of the log.
    tail -n 12 run.log | grep -qiE 'usage limit|rate limit|quota|too many requests' && { touch ../LIMIT; echo "$1 LIMIT"; exit 0; }
  done
  echo "$1 FAILED"
}
export -f one
[ $# -gt 0 ] || set -- a272e01f a81d52d0 019539dd 8cf6cf8c e8a3f3e4 41d2a220 2d4910e7 839bd90c 9f798707 25beef0d 0b0e13b5 b662d5f2 f0359df5 a678e728 7fca880d fc1f7b74
printf '%s\n' "$@" | xargs -P4 -I{} bash -c 'one {}'
[ ! -e LIMIT ]
