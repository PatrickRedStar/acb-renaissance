"""look.py DX DY [W_СЕК] : повернуть камеру мышью ходока (376 точек = 1 радиан) и пройти вперёд W_СЕК; затем координаты"""
import sys,time,os; sys.argv,a=[sys.argv[0]],[float(x) for x in sys.argv[1:]]; L=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,L); os.chdir(L)
import walk; g=walk.Game('look')
if len(a)>2 and a[2]: g.ev((1,17,1)); time.sleep(a[2]); g.ev((1,17,0)); time.sleep(.3)
g.mouse(int(a[0]),int(a[1])); time.sleep(.8); print(*('%.2f'%q for q in g.pos() or ()))
