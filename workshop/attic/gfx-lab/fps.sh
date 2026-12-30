#!/bin/bash
# fps.sh СЕК — кадры снаружи, ничего не трогает
S=${ACB_TMP:-/tmp/acb-lab}; export DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep ' :0 ' | grep -oE '/run/user/[^ ]*Xwaylandauth[^ ]*' | head -1); w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q "Assassin" && echo $w; done | tail -1); $S/fr $w $1 > $S/fps_$$.txt; python3 - $S/fps_$$.txt <<'P'
import sys,numpy as np
t=[float(x) for x in open(sys.argv[1])]; f=t[:1]
for x in t:
    if x-f[-1]>.002: f.append(x)
d=np.diff(f)*1000; print('%.1f к/с, медиана %.1f, 95%% %.1f, 99%% %.1f мс, худший %.0f, дольше 25 мс: %d из %d'%(1000/d.mean(),np.median(d),np.percentile(d,95),np.percentile(d,99),d.max(),(d>25).sum(),len(d)))
P
