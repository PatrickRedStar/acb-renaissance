import sys,struct
from pathlib import Path
T=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(T.parent/'next/plaster'))
sys.dont_write_bytecode=True
import ps3
ps3.MAIN=ps3.MAIN.replace('sunCut(middle,used,final,16384)','sunCut(middle,used,final,8192)')
exe=Path('ps3_8192'); ps3.build(T/'build13/module/gfx',exe)
import sm3dis as dis
for k in ('90aab900','546f0258'):
    raw=(T/'bench/lab'/(k+'.ps')).read_bytes()
    for h in (0,1,3,1|8,3|8,2|16,3|16,1|24,3|24):
        try: v=ps3.variant('./'+str(exe),raw,h)
        except Exception as e: print(k,h,'error',e); continue
        print(k,'have',h,'lay',v['lay'],'temps',v['temps'],'wall words',len(v['code'])//4,'sun words',len(v['shadow'])//4)
