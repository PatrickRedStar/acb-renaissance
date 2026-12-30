#!/bin/bash
# walkbuild.sh ВЫХОД : модуль из репозитория + строка «ГДЕ x y z час» в журнале раз в 20 кадров, только для ходока walk.py
S=${ACB_TMP:-/tmp/acb-lab}; L=$(dirname "$(readlink -f "$0")"); export ACB_LIVE=$L; mkdir -p $S; rm -rf $S/walk; git clone -q $L/../.. $S/walk; cp -r $L/../../next/. $S/walk/next/; cp $L/../../tools/next.py $S/walk/tools/
python3 -I - $S/walk <<'P'
import sys; p=sys.argv[1]+'/tools/next.py'; s=open(p).read(); a="    dll=plugin(g,'gfx_roma01')\n"; assert s.count(a)==1
s=s.replace(a,'''    b=(g/'ao.h').read_text(); k='    clar(d, dst);\\n'; assert b.count(k)==1
    b=b.replace(k,k+' if (frameNo % 15 == 0) Log("ГДЕ %d %d %d %d %d %d", (int)(cmE[0]*100), (int)(cmE[1]*100), (int)(cmE[2]*100), (int)(cmW[8]*1000), (int)(cmW[9]*1000), (int)(skTod[0]*2400));'+chr(10)); (g/'ao.h').write_text(b)
'''+a); open(p,'w').write(s)
P
cd $S/walk && rm -rf "$1" && python3 tools/next.py --out "$1" > $S/walk.log 2>&1 || { grep -v warning $S/walk.log | tail -5; exit 1; }; ls -la "$1/dist/gfx_roma01.dll" | cut -c20-70
