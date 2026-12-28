"""Run lock.h and vitals.h natively on a made-up address space, switched on and off."""
from pathlib import Path
import subprocess,sys,tempfile
HERE=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as t:
    subprocess.run(['clang','-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Wno-int-to-pointer-cast','-Wno-pointer-to-int-cast','-Wno-void-pointer-to-int-cast','-Wno-misleading-indentation','-Wno-format','-Wno-unused-function',str(HERE/'test_vitals.c'),'-o',t+'/t'],check=True)
    for env in ({},{'ACB_VITALS':'0'}): subprocess.run([t+'/t'],check=True,env=env)
sys.path.insert(0,str(HERE)); import space
got=space.read(['00100000-00300000 rw-p 0 00:00 0 \n','00300000-10300000 ---p 0 00:00 0 \n','20300000-20400000 rw-s 0 00:06 9 /dev/nvidiactl\n','ffffe000-100001000 r--p 0 00:00 0 [x]\n'])
assert got==dict(used=3,gpu=1,empty=256,holes=3836,largest_empty=256,largest_hole=3579),got
