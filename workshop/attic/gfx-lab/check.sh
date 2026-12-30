#!/bin/bash
# check.sh МОДУЛЬ... — проверки перед выпуском на стенде. Запускать через heavy.sh
cd "$(dirname "$0")/.." || exit 1
export S=${S:-${ACB_TMP:-/tmp/acb-lab}} CPUS=0-15
[ -n "$1" ] || { echo "Не указан модуль"; exit 1; }
log=$(mktemp) || exit 1
trap 'rm -f "$log"' EXIT
bad=0
# Проверяем каждый запуск отдельно и до обрезки строк. «дожили» печатает и проверка цвета.
check_run() {
    local expected=$1 status=0
    shift
    "$@" >"$log" 2>&1 || status=$?
    grep -aE 'дожили|провал|КОД|wassert|модуль|error|разошлось|^проход |^небо:|^тень фонаря|кустики:|^цена Get|^числа тени: случай' "$log" | cut -c1-220
    if ((status)) || grep -aqE 'провал|^КОД [1-9]|wassert' "$log" || ! grep -aqE "$expected" "$log"; then
        echo "НЕТ УСПЕШНОГО ИТОГА ($status): $expected"; bad=1
    fi
}
check_module() {
    grep -aF "модуль $1.dll:" "$S/dts/gfx_log.txt" | grep -Eq 'Attach [1-9a-fA-F]' || { echo "Не загружен $1.dll"; bad=1; }
}
for m in "$@"; do
    echo "== $m $(date +%T)"
    M=$m.dll check_run '^дожили$' timeout 45 bash gfx/layertest.sh "$m"
    check_module "$m"
    ALL=1 LAYER=$m.dll TLIM=48 check_run '^врезка:.*шейдеров [1-9][0-9]*, рисований [1-9][0-9]*, итог 0, показ 0, карта 0, поток 1 -> дожили' timeout 62 bash gfx/strandtest.sh -DSUNH=300
    check_module "$m"
done
python3 -I - "$S/dts" <<'P' || bad=1
import sys,os,numpy as np
from PIL import Image
a=np.asarray(Image.open(os.environ['ACB_GLOW_FRAME']).convert('RGB').resize((2560,1440)))[...,::-1]; b=np.full((1440,2560,4),255,np.uint8); b[...,:3]=a; b.tofile(sys.argv[1]+'/lt_c.raw'); np.full((1440,2560),1.0001-.1/3,np.float32).tofile(sys.argv[1]+'/lt_z.raw')
P
check_run '^кустики: дожили' timeout 60 bash gfx/cluttest.sh
for n in 0 1; do
    TLIM=20 check_run "^ореолы: пламени $n,.*дожили" timeout 35 bash gfx/strandtest.sh -DLIGHTT=9.f,9.f -DLTK=0 -DHALOT=$n
done
TLIM=30 check_run '^мягкая тень.*дожили' timeout 45 bash gfx/strandtest.sh -DSUNB=1.3f -DSUNN=8 -DSMT -DSUNL=1600
for ps in bb35ca11 da125f71; do
    echo "Проверка резкости $ps"
    DOFPS=$ps TLIM=20 check_run '^резкость: ошибка.*дожили' timeout 35 bash gfx/strandtest.sh -DDOFT -DNOSUN
done
TLIM=30 check_run '^небо: ошибок 0,.*дожили' timeout 45 bash gfx/strandtest.sh -DSKYT=12.f,17.5f,19.6f,1.f
cp "$S/strand_test.jpg" "$S/check_sky.jpg" || bad=1
TLIM=30 check_run '^дожили$' timeout 45 bash gfx/strandtest.sh -DTONE
for n in 0 1 2; do grep -aqx "проход $n: 0" "$log" || { echo "Ошибка прохода цвета $n"; bad=1; }; done
cp "$S/strand_test.jpg" "$S/check_tone.jpg" || bad=1
TLIM=12 check_run '^солнце:.*дожили' timeout 20 bash gfx/strandtest.sh -DLITT
TLIM=12 check_run '^учёт ссылок:.*ошибка 0 -> дожили' timeout 20 bash gfx/strandtest.sh -DHOLDT -DNOSUN
TLIM=12 check_run '^огонь: 0, отличий 0 -> дожили$' timeout 30 bash gfx/firebench.sh f79700f5 2 2 2.1f -DFALIEN -DFSB=2 -DFDB=6      # незнакомое смешивание рисует игра
TLIM=12 check_run '^числа тени: ошибок 0, замен 4 -> дожили$' timeout 20 bash gfx/strandtest.sh -DSUNZT
TLIM=12 check_run '^рваная ткань: 0, вызовов 246, замен 12, ошибок 0 -> дожили$' timeout 20 bash gfx/strandtest.sh -DTEART -DNOSUN
TLIM=12 check_run '^сброс:.*дожили' timeout 20 bash gfx/strandtest.sh -DRSTT -DHG=0.24f
STAND=$S/dts python3 ai_textures/lampview.py >/dev/null || bad=1
TLIM=20 check_run '^тень фонаря: кадр ' timeout 35 bash gfx/strandtest.sh -DLIGHTT=9.f,9.f -DLTK=0 -DLAMPT=1
CMP=$S/dts check_run '^тень фонаря: видеокарта.*дожили' timeout 40 python3 ai_textures/lampview.py "$S/check_lamp.jpg"
echo "проверки закончены $(date +%T)"
if ((bad)); then echo "ВЫПУСКАТЬ НЕЛЬЗЯ"; exit 1; fi
echo "ВСЁ ПРОШЛО"
