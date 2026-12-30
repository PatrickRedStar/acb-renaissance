"""aomap.py ИМЯ — карта теней из пары S/ИМЯ_0.png, S/ИМЯ_1.png: белое = без изменений; и среднее затемнение по третям кадра"""
import sys,numpy as np; from PIL import Image
S='/tmp/acb-lab/'; n=sys.argv[1]; a,b=[np.asarray(Image.open(f'{S}{n}_{k}.png').convert('RGB').resize((1280,720),Image.BOX),np.float32).sum(-1) for k in(0,1)]; r=np.clip((b+3)/(a+3),0,1)
print('среднее затемнение: верх %.0f%%, середина %.0f%%, низ %.0f%%; сильнее 40%% темнеет %.1f%% точек'%(*[100*(1-r[i*240:(i+1)*240].mean()) for i in range(3)],100*(r<.6).mean())); Image.fromarray((r*255).astype(np.uint8)).save(f'{S}{n}_m.png')
