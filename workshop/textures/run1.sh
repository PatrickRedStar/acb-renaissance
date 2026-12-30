#!/bin/bash
# run1.sh DIR: one Codex painting under the global slot limit (file slots). Sends only DIR/old.png and DIR/prompt.txt.
F=$(dirname "$(readlink -f "$0")"); cd "$1" || exit 1; mkdir -p "$F/lock"
for try in 1 2; do
  [ -s new.png ] && exit 0
  while :; do
    [ -e "$F/LIMIT" ] && { echo "$1 LIMIT"; exit 3; }
    n=$(cat "$F/slots")
    for i in $(shuf -i 1-"$n"); do exec 9>"$F/lock/$i"; flock -n 9 && break 2; done
    sleep $((RANDOM % 4 + 2))
  done
  nice -n19 timeout 900 codex exec --ignore-user-config --ephemeral --skip-git-repo-check -C "$PWD" -s workspace-write -i old.png - < prompt.txt > run.log 2>&1 9>&-
  flock -u 9
  [ -s new.png ] && { echo "$1 ok"; exit 0; }
  tail -n 12 run.log | grep -qiE 'usage limit|quota' && { touch "$F/LIMIT"; echo "$1 LIMIT"; exit 3; }
  tail -n 12 run.log | grep -qiE 'rate limit|too many requests|429' && { echo "$1 rate limited"; sleep 60; }
done
echo "$1 FAILED"; exit 1
