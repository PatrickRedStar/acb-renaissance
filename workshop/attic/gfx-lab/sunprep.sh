#!/bin/bash
# sunprep.sh — мягкие тени для ВСЕХ шейдеров игры (gfx/sh_all) в кэш игры, пока она закрыта. Игра запустилась — сборка сама останавливается
cd "$(dirname "$0")"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; pgrep -x ACBSP.exe >/dev/null && { echo "игра запущена, не начинаю"; exit 1; }
rm -rf "$S/cutall"; bash sunall.sh "$PWD/sh_all" "$S/cutall"; SRC=$S/cutall CPUS=0-15 NICE=19 PAR=3 setsid bash shprep.sh & p=$!
while kill -0 $p 2>/dev/null; do pgrep -x ACBSP.exe >/dev/null && { kill -- -$p; echo "игра запустилась: остановлено"; break; }; sleep 2; done; wait $p 2>/dev/null; rm -rf "$S/cutall"
