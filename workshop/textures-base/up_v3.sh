#!/bin/bash
# Увеличение x4: рельеф, интерфейс, карта — animevideov3; поверхности — x4plus. Низкий приоритет, чтобы не мешать игре.
cd ai_textures/work_v3; R=../../tools/realesrgan
up(){ nice -n 19 $R/realesrgan-ncnn-vulkan -i $1 -o $2 -n $3 -s 4 -m $R/models -g 0 -j 2:1:4 > $1.log 2>&1; }
(up rgb_v0 o_rgb realesr-animevideov3; up alp_v0 o_alp realesr-animevideov3) &
(up rgb_v1 o_rgb realesr-animevideov3; up alp_v1 o_alp realesr-animevideov3) &
(up rgb_p o_rgb realesrgan-x4plus) &
wait; echo "$(ls o_rgb | wc -l) $(ls o_alp | wc -l)"
