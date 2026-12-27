"""Увеличение x4 всего остатка лёгкой моделью на встроенной графике (-g 1), порциями; каждая картинка сверяется с исходной. Тяжёлую модель туда не пускать: роняет вычислительный блок."""
import os,sys,time,subprocess,shutil,numpy as np
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
W="ai_textures/work_v5"; B="tools/realesrgan"; T0=time.time()
def ok(a):
    src,out=a
    try: s=Image.open(src).convert("RGB"); o=Image.open(out).convert("RGB")
    except Exception: return False
    return o.size==(s.size[0]*4,s.size[1]*4) and np.abs(np.asarray(o.resize(s.size,Image.BOX),np.float32)-np.asarray(s,np.float32)).mean()<float(os.environ.get("TH","9"))
bad=[]; n=0
R="rtx" in sys.argv[1:]      # rtx: то же, что без ключа, но на RTX и только пока игра закрыта
X="x" in sys.argv[1:]      # x: тяжёлая модель на RTX для материалов, только пока игра закрыта
os.makedirs(W+"/o_rgb_x",exist_ok=True); N,G,MD=(12,"0","realesrgan-x4plus") if X else (120,"1","realesr-animevideov3"); G,N=("0",60) if R else (G,N); C=f"{W}/chunk"+"_x"*X+"_r"*R
for d,o in (("r0","o_rgb_x"),("r2","o_rgb_x")) if X else (("r0","o_rgb"),("r2","o_rgb"),("r3","o_rgb"),("alp","o_alp")):
    fs=[f for f in sorted(os.listdir(f"{W}/{d}")) if not os.path.exists(f"{W}/{o}/{f}")]; fs.sort(key=lambda f:os.path.getsize(f"{W}/{d}/{f}"),reverse=d!="r3")
    for i in range(0,len(fs),N):
        while (X or R) and subprocess.run(["pgrep","-x","ACBSP.exe"],capture_output=True).returncode==0: time.sleep(5)
        c=fs[i:i+N]; t=C; u=C+"_o"; [shutil.rmtree(x,ignore_errors=True) for x in (t,u)]; os.makedirs(t); os.makedirs(u); [os.link(f"{W}/{d}/{f}",f"{t}/{f}") for f in c]
        r=subprocess.run(["nice","-n","19",f"{B}/realesrgan-ncnn-vulkan","-i",t,"-o",u,"-n",MD,"-s","4","-t","256","-m",f"{B}/models","-g",G,"-j","2:2:6" if R else "1:1:2"],capture_output=True,text=True)
        with ThreadPoolExecutor(3) as P: g=list(P.map(ok,[(f"{t}/{f}",f"{u}/{f}") for f in c]))
        for f,k in zip(c,g):
            if k: os.replace(f"{u}/{f}",f"{W}/{o}/{f}"); n+=1
            else: bad.append(f"{d}/{f}")
        fl=r.stderr.count("failed"); print(f"{time.time()-T0:.0f} с {d} {i+len(c)}/{len(fs)} готово {n}, негодных {len(bad)}, сбоев {fl}",flush=True)
        if fl: print("СТОП: сбой видеокарты"); sys.exit(1)
[shutil.rmtree(x,ignore_errors=True) for x in (C,C+"_o")]; print("всё",n,"негодные",bad[:20])
