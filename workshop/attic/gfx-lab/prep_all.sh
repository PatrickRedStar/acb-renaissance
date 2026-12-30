#!/bin/bash
# prep_all.sh [шаги] — собрать заранее в кэш игры всё, что новый модуль покажет впервые: стены и плиты с рельефом, листву у камеры, шейдеры из gfx_sh, все остальные с мягкой тенью. Шаги: walls leaves game all (по умолчанию все).
# Только при закрытой игре; запустилась — сборка сама останавливается. Папки wsh6 и leafsh — шейдеры игры, к которым подходит рельеф и просвет.
cd "$(dirname "$0")"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; pgrep -x ACBSP.exe >/dev/null && { echo "игра запущена, не начинаю"; exit 1; }
run() { echo "== $1 $(date +%T)"; shift; setsid env "$@" bash shprep.sh & p=$!; while kill -0 $p 2>/dev/null; do pgrep -x ACBSP.exe >/dev/null && { kill -- -$p; echo "игра запустилась: остановлено"; exit 1; }; sleep 1; done; wait $p; }
for s in ${@:-walls leaves game all}; do case $s in
  walls) run "стены и плиты" KIND=24 PARTN=30 PAR=8 SRC=$S/wsh6;;
  leaves) run "листва" KIND=32 PARTN=30 PAR=1 SRC=$S/leafsh;;
  game) run "шейдеры из игры" KIND=0 PARTN=320 PAR=7 "SRC=$G/gfx_sh";;
  all) rm -rf "$S/cutall"; bash sunall.sh "$PWD/sh_all" "$S/cutall" >/dev/null; run "все с мягкой тенью" KIND=0 PARTN=200 PAR=8 NICE=19 SRC=$S/cutall; rm -rf "$S/cutall";;
esac; done; echo "готово $(date +%T)"
