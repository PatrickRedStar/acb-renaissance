"""river.py ИМЯ СЛОЙ... : герой уже в воде. Для каждого лабораторного слоя (0 — как в сборке) ведёт камеру вверх и вниз и снимает на ходу: shots/ИМЯ_NNN.jpg по два кадра на слой"""
import sys,time,os,threading,subprocess; name,layers=sys.argv[1],sys.argv[2:]; sys.argv=sys.argv[:1]; L=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,L); os.chdir(L)
import walk; g=walk.Game(name); print('место',g.pos())
def sweep(dy,sec):
    n=int(sec*125); t=time.time(); q=0
    for i in range(n): w=dy*(i+1)//n; g.ev((2,1,w-q)); q=w; time.sleep(max(0,t+sec*(i+1)/n-time.time()))
for k in layers:
    subprocess.run(['bash','lab.sh',k,'0' if k=='0' else '1']); time.sleep(.7)
    for dy in (-420,420):
        th=threading.Thread(target=sweep,args=(dy,.9)); th.start(); time.sleep(.4); g.grab('слой %s %d'%(k,dy)); th.join(); time.sleep(.5)
subprocess.run(['bash','lab.sh','0','0']); print('кадров',g.n,'место',g.pos())
