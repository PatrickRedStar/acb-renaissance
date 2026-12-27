"""Цена частей модуля в живой игре: варианты lab.txt меняются по кругу, кадры снаружи (S/fr). labfps.py СЕКУНД ПОВТОРОВ имя=18:1 ... -> средний и медленный кадр, загрузка карты по вариантам"""
import sys,os,subprocess,time,glob,numpy as np
sys.path.insert(0,'ai_textures'); from labseq import num,G,S
sec,rep=float(sys.argv[1]),int(sys.argv[2]); V=[(x.split('=',1)[0],num(x.split('=',1)[1])) for x in sys.argv[3:]]
w=subprocess.run("for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q Assassin && echo $w; done | tail -1",shell=True,capture_output=True,text=True).stdout.strip(); R={n:[] for n,_ in V}; U={n:[] for n,_ in V}
for r in range(rep):
    for n,s in V:
        open(G,'w').write(s); time.sleep(.7); q=subprocess.Popen(['nvidia-smi','--query-gpu=utilization.gpu,power.draw','--format=csv,noheader,nounits','-lms','300'],stdout=subprocess.PIPE,text=True); t=[float(x) for x in subprocess.run([S+'fr',w,str(int(sec))],capture_output=True,text=True).stdout.split()]; q.terminate(); f=t[:1]
        for x in t:
            if x-f[-1]>.002: f.append(x)
        R[n]+=list(np.diff(f)*1000); U[n]+=[[float(v) for v in l.split(',')] for l in q.stdout.read().splitlines() if l.count(',')==1][1:]
open(G,'w').write('0')
for n,_ in V: d=np.array(R[n]); u=np.array(U[n]).mean(0); print('%-12s средний %.2f мс (%.1f к/с), 95%% %.1f, 99%% %.1f, худший %.0f; карта %.0f%%, %.0f Вт'%(n,d.mean(),1000/d.mean(),np.percentile(d,95),np.percentile(d,99),d.max(),u[0],u[1]))
