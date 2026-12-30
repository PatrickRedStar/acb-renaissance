"""drop.py N : N раз отпустить руки (Shift), напечатать координаты"""
import sys,os,time; n=int(sys.argv[1]); sys.argv=sys.argv[:1]; L=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,L); os.chdir(L); import walk; g=walk.Game('look')
for _ in range(n): g.ev((1,42,1)); time.sleep(.25); g.ev((1,42,0)); time.sleep(1.3)
time.sleep(.5); print(*('%.2f'%q for q in g.pos() or ()))
