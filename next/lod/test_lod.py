"""Run lod.h natively: the right bytes are patched, any other byte leaves the image alone, ACB_LOD=100 does nothing."""
from pathlib import Path
import os,subprocess,tempfile
HERE=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='lod-') as t:
    subprocess.run(['clang','-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Werror','-Wno-unused-function','-I',HERE,HERE/'test_lod.c','-o',t+'/t'],check=True)
    for value,pct in ((None,50),('100',100),('50',50),('25',25),('5',20),('400',100),('',50),('half',50),('12345678',50)):
        env={k:v for k,v in os.environ.items() if k!='ACB_LOD'}
        if value is not None: env['ACB_LOD']=value
        subprocess.run([t+'/t',str(pct)],check=True,env=env)
