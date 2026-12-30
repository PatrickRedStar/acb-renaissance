S="$(cd "$(dirname "$0")" && pwd)"/; P="$(cd "$(dirname "$0")/../../../next/props" && pwd)"; cd $S
for f in house dump; do clang -std=gnu11 -O2 -w -I$P $f.c -lm -o $f || exit 1; done; ./dump > /dev/null
for i in 0 4.6 9.2 13.8 18.4 20.7; do taskset -c 12-15 nice -n19 ./house $i real.bin real.txt h$i.txt h$i.bin | grep "kinds\|worst"; done
taskset -c 12-15 nice -n19 python3 -IB cover.py 0 4.6 9.2 13.8 18.4 20.7 2>&1 | tail -30 | cut -c1-230
awk '$3==10{n[$2]++; c++} END{for(k in n) h++; print "cloths",c+0,"on houses",h+0}' h*.txt
