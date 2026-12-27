"""Produce a content inventory. Never put texture bytes or local paths into git."""
from pathlib import Path
import argparse,hashlib,time,sys,stat,struct,collections
def inventory(folder,rate):
    totals=collections.Counter()
    files=sorted(folder.iterdir())
    if not files:raise ValueError('Empty texture directory')
    for f in files:
        before=f.lstat()
        if not stat.S_ISREG(before.st_mode) or not f.name.isascii() or any(c in f.name for c in '\t\n\r '):
            raise ValueError(f.name)
        digest=hashlib.sha256()
        with f.open('rb') as stream:
            chunk=stream.read(20)
            if f.suffix=='.tex':
                magic,w,h,fmt,m=struct.unpack('<4sIIII',chunk)
                if magic!=b'HD01' or not (w and h and m):raise ValueError(f.name)
                totals[(w,h)]+=1
            while chunk:
                digest.update(chunk)
                if rate and len(chunk)>=1024:time.sleep(len(chunk)/1048576/rate)
                chunk=stream.read(524288)
        now=f.lstat()
        if (before.st_size,before.st_mtime_ns,before.st_ino)!=(now.st_size,now.st_mtime_ns,now.st_ino):
            raise ValueError('File changed during scan')
        print(f'{digest.hexdigest()}\t{now.st_size}\t{f.name}')
    print('Texture sizes',totals,file=sys.stderr)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('dir',type=Path)
    p.add_argument('--mb',type=float,default=32,help='Limit read speed in MiB/s. 0 removes the limit')
    a=p.parse_args()
    inventory(a.dir,a.mb)
