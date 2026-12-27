"""Verify y6, stage a complete graphics pack from local resources and restore it offline."""
import argparse, contextlib, fcntl, hashlib, json, os, re, shutil, subprocess, tempfile
from pathlib import Path
from build import ROOT,sha

BASE=ROOT/'stable'
VAULT=ROOT.parent.parent/'work/night/vault/y6'
GAME=Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'
NAMES=('gfx_hd','d3d9.dll','dxvk.conf','gfx_y6.dll','gfx_auto.txt')
def check(ok,reason):
    if not ok: raise ValueError(reason)
def local(path):
    path=Path(path).absolute()
    check('..' not in path.parts and not any(p.is_symlink() for p in (path,*path.parents)),
          'Symlinked or ambiguous path: '+str(path))
def files():
    p=BASE/'release.json'
    local(p)
    entries=json.loads(p.read_text())['files']
    check(set(entries)==set(NAMES[1:]),'Unexpected release manifest')
    return entries
def verify_code(root):
    local(root)
    for name,info in files().items():
        p=root/name
        check(not p.is_symlink() and p.is_file() and sha(p)==info['sha256'],'Changed '+name)
def check_hd(assets,deep=False):
    local(assets); local(BASE/'gfx_hd.tsv')
    check(assets.is_dir() and not assets.is_symlink(),'Expected a local gfx_hd directory')
    rows=(BASE/'gfx_hd.tsv').read_text().splitlines()
    check(len(rows)==9751,'Wrong catalog length')
    check(len(list(assets.iterdir()))==len(rows),'HD file count changed')
    seen=set()
    for row in rows:
        digest,size,name=row.split('\t')
        check(re.fullmatch(r'[a-z0-9_]+\.(tex|bin)',name) and name not in seen,'Unexpected HD name')
        seen.add(name)
        p=assets/name
        check(not p.is_symlink() and p.is_file() and p.stat().st_size==int(size),'Wrong HD size '+name)
        if deep or name=='index.bin':
            check(sha(p)==digest,'Wrong HD content '+name)
def closed():
    check(subprocess.run(['pgrep','-ix',r'ACBSP\.exe|ACRSP\.exe'],stdout=subprocess.DEVNULL).returncode==1,
          'Game or other release active. Retry after exit.')
def copy_tree(assets,dest):
    dest.mkdir(parents=True,exist_ok=False)
    subprocess.run(['cp','-a','--reflink=auto','--',assets,dest/'gfx_hd'],check=True)
    for name in NAMES[1:]:shutil.copy2(BASE/name,dest/name)
def stage(assets,dest,quick=False):
    local(assets); local(dest)
    for source in (assets, BASE):
        check(not dest.resolve().is_relative_to(source.resolve()),'Stage outside the asset source and release')
    check(not os.path.lexists(dest),'Stage requires a new directory')
    verify_code(BASE); check_hd(assets)
    copy_tree(assets,dest)
    prepared=snapshot(dest)
    verify_code(dest); check_hd(dest/'gfx_hd',not quick)
    return prepared
def state(p):
    check(not p.is_symlink(),'Unexpected link: '+p.name)
    if not p.exists():return None
    q=p.stat()
    if p.name!='gfx_hd':
        check(p.is_file(),'Not a regular file: '+p.name)
        digest=sha(p)
    else:
        check(p.is_dir(),'Expected a real HD directory')
        # Directory mtime alone misses edits in place. The immediate child
        # files retain ctime across a rename of their parent directory.
        tree=hashlib.sha256()
        for f in sorted(p.iterdir()):
            check(not f.is_symlink() and f.is_file(),'Unexpected HD entry: '+f.name)
            st=f.stat()
            tree.update(os.fsencode(f.name)+b'\0')
            tree.update(str((st.st_dev,st.st_ino,st.st_size,st.st_mtime_ns,st.st_ctime_ns)).encode())
        digest=tree.hexdigest()
    return [q.st_dev,q.st_ino,q.st_size,q.st_mtime_ns,digest]
def idle(game):
    closed()
    local(game/'ACBSP.exe')
    check((game/'ACBSP.exe').is_file() and not os.path.lexists(game/'gfx_plug.txt'),'Wrong game or hot swap pending')
    check(not any((game/n).is_symlink() for n in NAMES),'Symlinked installation needs separate review')
@contextlib.contextmanager
def lock(game):
    local(game)
    fd=os.open(game,os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW)
    try:
        fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
        yield
    finally:os.close(fd)
def snapshot(root):
    local(root)
    return {n:state(root/n) for n in NAMES}
def replace(game,staged,backup,old,new,retire=False):
    operations=[]
    def move(src,dst):
        local(src); local(dst)
        check(not os.path.lexists(dst),'Unexpected destination: '+dst.name)
        operations.append((src,dst))
        os.rename(src,dst)
    try:
        for n in NAMES:
            idle(game)
            check(state(game/n)==old[n] and state(staged/n)==new[n],'Changed before swap: '+n)
            if old[n] is not None:move(game/n,backup/n)
            if new[n] is not None:move(staged/n,game/n)
        check(snapshot(game)==new and snapshot(backup)==old,'Changed during swap')
        idle(game)
        if retire:
            # The saved directory now contains only its receipt. Keep it
            # alongside the outgoing package, freeing its name for another run.
            move(staged,backup/'receipt')
    except BaseException:
        for src,dst in reversed(operations):
            local(src); local(dst)
            if not os.path.lexists(dst):continue
            check(not os.path.lexists(src),'Concurrent change during rollback; keep local backup')
            os.rename(dst,src)
        raise
def restore(game,assets):
    idle(game)
    before=snapshot(game)
    if before['gfx_auto.txt'] is not None:
        check((game/'gfx_auto.txt').read_bytes().strip()==b'gfx_y6.dll','Different active module. Preserve the newer installation.')
    save=game/'.acb-y6-backup'
    check(not os.path.lexists(save),'A previous restoration exists')
    with tempfile.TemporaryDirectory(dir=game,prefix='.acb-stage-') as tmp:
        staged=Path(tmp)/'graphics'
        after=stage(assets,staged)
        idle(game)
        check(snapshot(game)==before,'Installation changed during staging')
        save.mkdir()
        try:
            # Create the receipt before the first move. All renames are local.
            with (save/'state.json').open('x') as f:
                json.dump({'new':after,'old':before},f)
                f.flush(); os.fsync(f.fileno())
            replace(game,staged,save,before,after)
        except BaseException:
            # Never remove a displaced original if rollback itself failed.
            local(save)
            if not any(os.path.lexists(save/n) for n in NAMES):
                (save/'state.json').unlink(missing_ok=True)
                save.rmdir()
            raise
def undo(game):
    idle(game)
    save=game/'.acb-y6-backup'
    local(save/'state.json')
    check(save.is_dir() and (save/'state.json').is_file(),'No local restoration to undo')
    receipt=json.loads((save/'state.json').read_text())
    old,new=receipt['old'],receipt['new']
    check(snapshot(game)==new and snapshot(save)==old,'Unexpected files. Preventing overwrite.')
    verify_code(game); check_hd(game/'gfx_hd',True)
    check(snapshot(game)==new and snapshot(save)==old,'Changed during verification')
    archive=Path(tempfile.mkdtemp(dir=game,prefix='.acb-y6-retired-'))
    try:
        replace(game,save,archive,new,old,retire=True)
    except BaseException:
        if not any(archive.iterdir()):archive.rmdir()
        raise
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('action',choices=['status','verify','stage','restore','undo'],nargs='?',default='status')
    p.add_argument('--game',type=Path,default=GAME)
    p.add_argument('--assets',type=Path,help='Local y6 gfx_hd, no game archives')
    p.add_argument('--out',type=Path)
    a=p.parse_args()
    assets=a.assets or (VAULT/'gfx_hd' if (VAULT/'gfx_hd').is_dir() else a.game/'gfx_hd')
    try:
        local(a.game); verify_code(BASE)
        if a.action in ('status','verify'):
            if a.action=='verify':closed()
            check_hd(assets,a.action=='verify')
            print('Source',assets)
            print('Release files valid. HD checks:', 'all SHA-256' if a.action=='verify' else 'sizes and index only')
            local(a.game/'gfx_auto.txt')
            print('Selected:',(a.game/'gfx_auto.txt').read_bytes()[:64] if (a.game/'gfx_auto.txt').is_file() else 'none')
        elif a.action=='stage':
            closed()
            check(a.out is not None and not a.out.resolve().is_relative_to(a.game.resolve()),'Set a new --out outside the game')
            stage(assets,a.out);print('Staged at',a.out)
        else:
            with lock(a.game):
                if a.action=='restore':restore(a.game,assets)
                else:undo(a.game)
            print('OK',a.action)
    except (OSError,ValueError,KeyError,TypeError,subprocess.CalledProcessError) as e:
        p.exit(2,'Stopped. '+str(e)+'\n')
