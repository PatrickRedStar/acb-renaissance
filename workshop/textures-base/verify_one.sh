#!/bin/bash
# verify_one.sh <исходный forge>: сверяет его с собранным, пишет отчёт рядом
n=$(basename "$1")
python3 ai_textures/verify_acb.py "$1" "ai_textures/work_acb/forge_v2/$n" > "ai_textures/work_acb/verify_v2/$n.txt" 2>&1 || echo "FAILED $n"
