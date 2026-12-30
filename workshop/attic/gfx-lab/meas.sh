S=${ACB_TMP:-/tmp/acb-lab}; export DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep ' :0 ' | grep -oE '/run/user/[^ ]*Xwaylandauth[^ ]*' | head -1)
w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q "Assassin" && echo $w; done | tail -1)
sed -i 's/T0<45/T0<40/; s/H\/45/H\/40/; s/rows.append((round(time.time()-T0,2)/rows.append((round(time.time(),2)/' $S/smp.py
L="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/gfx_log.txt"; s0=$(stat -c %s "$L"); l0=$(stat -c %s $S/start.log)
(for i in $(seq 250); do echo "$(date +%s.%N) $(stat -c %s "$L") $(stat -c %s $S/start.log)"; sleep .1; done) > $S/logs.txt &
$S/fr $w 25 > $S/fr.txt & nvidia-smi --query-gpu=utilization.gpu,clocks.gr,memory.used,power.draw --format=csv,noheader,nounits -lms 500 > $S/gpu.txt & N=$!
python3 $S/smp.py; sleep .5; kill $N; echo "gfx_log +$(( $(stat -c %s "$L") - s0 )) байт, журнал отладки +$(( $(stat -c %s $S/start.log) - l0 )) байт"
awk -F, '{u+=$1;c+=$2;m=$3;if($1>x)x=$1} END{print "GPU среднее",u/NR,"% макс",x,"% частота",c/NR,"память",m}' $S/gpu.txt
python3 - <<'P'
S="${ACB_TMP:-/tmp/acb-lab}/"; t=[float(x) for x in open(S+"fr.txt")]; f=[t[0]] if t else []
for x in t:
    if x-f[-1]>.002: f.append(x)
d=[(b-a)*1000 for a,b in zip(f,f[1:])]; s=sorted(d); n=len(s)
if not n: print("кадров нет"); raise SystemExit
print("кадров",n,"средний FPS",round(n/(f[-1]-f[0]),1),"мс: медиана",round(s[n//2],1),"99%",round(s[int(n*.99)],1),"99.9%",round(s[int(n*.999)],1),"макс",round(s[-1],1)); print("дольше 22 мс:",sum(x>22 for x in d),"дольше 33:",sum(x>33 for x in d),"дольше 60:",sum(x>60 for x in d))
g=[l.split() for l in open(S+"logs.txt")]; bad=sorted(((x,b) for x,b in zip(d,f[1:])),reverse=True)[:12]
for x,b in sorted(bad,key=lambda q:q[1]):
    w=[r for r in g if b-.35<float(r[0])<b+.15]; print(f"{b:.2f} {x:.0f} мс  gfx_log +{int(w[-1][1])-int(w[0][1]) if w else '?'}  отладка +{int(w[-1][2])-int(w[0][2]) if w else '?'}")
P
