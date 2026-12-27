"""Version-locked, reversible local trial. Default command is read-only."""
import argparse, contextlib, fcntl, hashlib, json, os, re, subprocess, tempfile
from pathlib import Path
from build import ROOT
GAME=Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'

MODULE='gfx_roma01.dll'
BACKUP='gfx_roma01.previous'
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def require(test,reason):
    if not test: raise ValueError(reason)
def idle():
    r=subprocess.run(['pgrep','-ix',r'ACBSP\.exe|ACRSP\.exe'],stdout=subprocess.DEVNULL)
    return r.returncode==1
def check_files(game,package):
    m=json.loads((package/'manifest.json').read_text())
    require(m['module']==MODULE and re.fullmatch(r'gfx_[0-9a-z]+\.dll',m['base'])
            and m['base']!=MODULE,'Unexpected module names')
    require((game/'ACBSP.exe').is_file(),'Not a Brotherhood installation')
    require(not (game/'gfx_auto.txt').is_symlink(),'Unexpected selector link')
    require(not os.path.lexists(game/'gfx_plug.txt'),'Pending hot swap')
    for f,h in ((game/m['base'],'base_sha256'),(package/MODULE,'module_sha256'),
                (game/'d3d9.dll','proxy_sha256'),(game/'gfx_hd/w_0ee03349.tex','height_sha256')):
        require(sha(f)==m[h],f'Changed {f.name}. Rebuild and recheck compatibility.')
    for name,h in m.get('additional',{}).items():
        require(re.fullmatch(r'[a-z0-9_]+\.tex',name) and sha(game/'gfx_hd'/name)==h,'Changed '+name)
    return m
def separate(path,data):
    with path.open('xb') as f:
        f.write(data); f.flush(); os.fsync(f.fileno())
def select(path,before,after):
    with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as t:
        temp=Path(t.name)
        t.write(after); t.flush(); os.fsync(t.fileno())
    try:
        require(idle() and not os.path.lexists(path.parent/'gfx_plug.txt') and path.read_bytes()==before,
                'Game started or selector changed. Cancelled.')
        temp.chmod(path.stat().st_mode & 0o777)
        os.replace(temp,path)
    finally:
        temp.unlink(missing_ok=True)
def action(game,package,cmd):
    cfg=game/'gfx_auto.txt'; target=game/MODULE; save=game/BACKUP
    data=cfg.read_bytes()
    if cmd=='undo':
        require(idle(),'Close game first')
        require(data==MODULE.encode() and save.is_file() and not save.is_symlink(),
                'No active trial or a newer release has taken over')
        m=json.loads(save.read_text())
        old=bytes.fromhex(m['previous'])
        require(re.fullmatch(rb'gfx_[0-9a-z]+\.dll',old.strip()) and old.strip()!=data and
                sha(game/old.strip().decode())==m['base_sha256'],'Backup base has changed')
        select(cfg,data,old)
        if target.is_file() and not target.is_symlink() and sha(target)==m['module_sha256']: target.unlink()
        save.unlink()
        return 'Restored '+old.strip().decode()
    m=check_files(game,package)
    if cmd=='status' and data.strip()==MODULE.encode():
        require(sha(target)==m['module_sha256'] and save.is_file(),'Incomplete trial')
        return 'Trial is active. Original selector is saved.'
    require(data.strip()==m['base'].encode(),'Another release selected. Rebuild before any trial.')
    require(not os.path.lexists(save) and not os.path.lexists(target),'Existing trial files. No changes.')
    if cmd=='status': return 'Files match '+m['base']+'. Trial is inactive. Game closed = '+str(idle())
    require(cmd=='enable' and idle(),'Close game before selecting a trial')
    dll=(package/MODULE).read_bytes()
    require(hashlib.sha256(dll).hexdigest()==m['module_sha256'],'Module changed')
    made=[]
    try:
        separate(target,dll); made.append(target)
        separate(save,json.dumps({**m,'previous':data.hex()}).encode()); made.append(save)
        require(check_files(game,package)==m and sha(target)==m['module_sha256'],'Files changed')
        select(cfg,data,MODULE.encode())
    except Exception:
        if cfg.read_bytes()==data:
            for f in reversed(made): f.unlink(missing_ok=True)
        raise
    return 'Trial selected for the next launch. Run undo after closing the game.'
@contextlib.contextmanager
def lock(folder):
    fd=os.open(folder,os.O_RDONLY|os.O_DIRECTORY)
    try:
        fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
        yield
    finally:
        os.close(fd)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('command',nargs='?',choices=['status','enable','undo'],default='status')
    p.add_argument('--game',type=Path,default=GAME)
    p.add_argument('--package',type=Path,default=ROOT/'dist')
    a=p.parse_args()
    try:
        with lock(a.game): print(action(a.game,a.package,a.command))
    except (ValueError,OSError,KeyError) as e: p.exit(2,'Stopped. '+str(e)+'\n')
