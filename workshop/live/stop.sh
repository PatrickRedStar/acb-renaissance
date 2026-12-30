#!/bin/bash
# stop.sh: закрыть только игру; Ubisoft Connect (upc.exe) остаётся
p=$(pgrep -x ACBSP.exe) || { echo "игра не запущена"; exit; }; kill $p; for i in $(seq 20); do pgrep -x ACBSP.exe >/dev/null || break; sleep .5; done; pgrep -x ACBSP.exe >/dev/null && { kill -9 $(pgrep -x ACBSP.exe); sleep 2; }; pgrep -x upc.exe >/dev/null && echo "закрыта, Ubisoft Connect жив" || echo "ВНИМАНИЕ: Ubisoft Connect закрылся"
