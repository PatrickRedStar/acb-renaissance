#!/bin/bash
# swap.sh СТАРАЯ НОВАЯ : быстро заменить сборку для владельца: закрыть игру, свежая копия сохранений, поставить, открыть игру в меню. Без проверочного обхода, второе сохранение не трогает.
set -e; L=$(dirname "$(readlink -f "$0")"); T=$(readlink -f $L/..)
bash $L/stop.sh; bash $L/first.sh new; bash $L/install.sh $T/.. $T/$1/bundle $T/.. $T/$2; bash $L/first.sh; timeout 75 bash $L/start.sh | tail -1; pgrep -x ACBSP.exe >/dev/null && echo "ГОТОВО $2, игра в меню"
