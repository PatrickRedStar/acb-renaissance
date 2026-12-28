"""Run lock.h and vitals.h natively on a made-up address space, switched on and off."""
from pathlib import Path
import subprocess,tempfile
HERE=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as t:
    subprocess.run(['clang','-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Wno-int-to-pointer-cast','-Wno-pointer-to-int-cast','-Wno-void-pointer-to-int-cast','-Wno-misleading-indentation','-Wno-format','-Wno-unused-function',str(HERE/'test_vitals.c'),'-o',t+'/t'],check=True)
    for env in ({},{'ACB_VITALS':'0'}): subprocess.run([t+'/t'],check=True,env=env)
