#!/bin/bash
# sunall.sh ПАПКА_С_ШЕЙДЕРАМИ КУДА — врезать мягкую тень во все подходящие шейдеры папки
cd "$(dirname "$0")"; B=$(mktemp -d); python3 - > $B/sunt_body.h <<'P'
s=open('sun.h').read(); print(s[s.index('static UINT sunCut('):s.index('static Sps *sunAt(')])
P
gcc -O2 -w -I. -I$B -o $B/sunt sunt.c && mkdir -p "$2" && find "$1" -name '*.ps' -print0 | xargs -0 -n 4000 $B/sunt "$2"; rm -rf "${B:?}"
