#!/bin/bash
# альфа всех вырезных текстур, в 4 потока и с низким приоритетом: игра не должна дёргаться
for i in 0 1 2 3; do nice -n 19 taskset -c 4-7 python3 ai_textures/fixalpha.py $i 4 & done; wait; ls gfx/hd_a | wc -l; date +%T
