"""dive.py ИМЯ СЛОЙ... : герой в воде. Для каждого слоя пишет видео shots/ИМЯ_СЛОЙ.mkv: камера вверх, вниз, нырок и всплытие"""
import sys,time,os,subprocess; name,layers=sys.argv[1],sys.argv[2:]; sys.argv=sys.argv[:1]; L=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,L); os.chdir(L)
import walk; g=walk.Game(name); w=g.x('-root','_NET_ACTIVE_WINDOW').split()[-1]
for k in layers:
    subprocess.run(['bash','lab.sh',k,'0' if k=='0' else '1']); time.sleep(.7); o=f'shots/{name}_{k}.mkv'
    r=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','x11grab','-framerate','60','-window_id',str(int(w,16)),'-i',':0','-t','7','-c:v','libx264','-preset','ultrafast','-qp','14','-pix_fmt','yuv444p',o],env=g.env,stdin=subprocess.DEVNULL); time.sleep(.6)
    g.mouse(0,-130); time.sleep(.7); g.mouse(0,260); time.sleep(.7); g.mouse(0,-130); time.sleep(.5); g.ev((1,57,1)); time.sleep(.25); g.ev((1,57,0)); r.wait(); print(k,r.returncode,os.path.getsize(o)>>20,'МБ')
subprocess.run(['bash','lab.sh','0','0'])
