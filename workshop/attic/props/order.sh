#!/usr/bin/env bash
# order.sh DIR_WITH_HEADERS TAG [file first count seeds frames]
set -eu
cd "$(dirname "$0")"; D=ord_$2; mkdir -p $D; cp "$1"/*.h "$1"/test_draw.c order.c $D/; [ -f neworder.h ] && cp neworder.h $D/
python3 - $D <<'P'
import sys
p=sys.argv[1]+'/test_draw.c'; s=open(p).read().replace('static unsigned long long clock_; static unsigned long long tsc(void) { return clock_; }','static unsigned long long clock_;\nstatic unsigned long long tsc(void) { return 0; }'); a='static unsigned long long tsc(void) { return 0; }'; assert a in s
s=s.replace(a,'#include <time.h>\nstatic unsigned long long tsc(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (t.tv_sec*1000000000ull + t.tv_nsec)*47/10; }').replace('#define MS 1000','#define MS 4700000ull'); open(p,'w').write(s)
P
[ -n "${DBG:-}" ] && python3 $DBG $D; true
clang -std=gnu11 -O2 -w ${CF:-} -I$D $D/order.c -lm -o $D/run
taskset -c 12-15 nice -n 19 ./$D/run "${@:3}"
