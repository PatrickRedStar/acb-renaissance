#!/bin/bash
# Нейросеть x4: цвет — x4plus (3 потока), рельеф и альфа листвы — animevideov3.
python3 - <<'P'
import pickle,os
W="ai_textures/work_v4"; m=pickle.load(open(W+"/meta.pkl","rb")); i=0
for d in("c0","c1","c2","n0","a0"): os.makedirs(f"{W}/{d}",exist_ok=True)
for k,v in m.items():
    s=f"{W}/rgb/{k:08x}.png"
    if os.path.exists(s) and not os.path.exists(f"{W}/o_rgb/{k:08x}.png"):
        d="n0" if v[5]=="nrm" else f"c{i%3}"; i+=1; t=f"{W}/{d}/{k:08x}.png"
        if not os.path.exists(t): os.link(s,t)
for f in os.listdir(W+"/alp"):
    if not os.path.exists(f"{W}/a0/{f}"): os.link(f"{W}/alp/{f}",f"{W}/a0/{f}")
P
cd ai_textures/work_v4; R=../../tools/realesrgan
up(){ nice -n 10 $R/realesrgan-ncnn-vulkan -i $1 -o $2 -n $3 -s 4 -m $R/models -g 0 -j 2:2:4 > $1.log 2>&1; }
up a0 o_alp realesr-animevideov3; up n0 o_rgb realesr-animevideov3 &
for i in 0 1 2; do up c$i o_rgb realesrgan-x4plus & done; wait
echo "готово: $(ls o_rgb | wc -l) цвет/рельеф, $(ls o_alp | wc -l) альфа"; grep -liE "failed|error" *.log
