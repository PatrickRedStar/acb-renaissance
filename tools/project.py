"""Read-only local game inventory. Produces portable JSON on stdout."""
import argparse, hashlib, json, os, re, shutil, struct, subprocess
from pathlib import Path

STEAM=Path.home()/'.local/share/Steam/steamapps/common'
KNOWN={
    'acb': ('Assassins Creed Brotherhood','ACBSP.exe',48190),
    'acr': ("Assassin's Creed Revelations",'ACRSP.exe',201870),
}
def info(p):
    if not p.is_file(): return None
    h=hashlib.sha256()
    with p.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''): h.update(chunk)
    return dict(name=p.name,bytes=p.stat().st_size,sha256=h.hexdigest())
def pe(p):
    with p.open('rb') as f:
        if f.read(2)!=b'MZ': raise ValueError('Missing DOS header')
        f.seek(60); f.seek(struct.unpack('<I',f.read(4))[0])
        if f.read(4)!=b'PE\0\0': raise ValueError('Missing PE signature')
        machine,_,_,_,_,_,flags,kind=struct.unpack('<HHIIIHHH',f.read(22))
    if kind not in (267,523): raise ValueError('Unknown optional header')
    data={'machine':hex(machine),'bits':32 if kind==267 else 64,
          'large_address_aware':bool(flags&0x20),'graphics_imports':None}
    if shutil.which('objdump'):
        cmd=subprocess.run(['objdump','-p',str(p)],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,
                           env={**os.environ,'LC_ALL':'C'},timeout=15)
        if cmd.returncode==0:
            s=cmd.stdout.decode('utf-8','replace')
            data['graphics_imports']=sorted(set(re.findall(
                r'\b(?:Direct3DCreate9(?:Ex)?|D3D1[012]CreateDevice(?:AndSwapChain)?|CreateDXGIFactory[12]?|vkCreateInstance|wglCreateContext)\b',s)))
    return data
def inspect(root,exe,appid):
    if Path(exe).name!=exe or not (root/exe).is_file(): raise ValueError('Expected the executable name in the game directory')
    obj={'steam_appid':appid,'program':info(root/exe),**pe(root/exe)}
    cfg=root/'gfx_auto.txt'
    active=cfg.read_bytes()[:64].split() if cfg.is_file() else []
    name=active[0].decode('ascii','replace') if active else ''
    obj['selected']=info(root/name) if re.fullmatch(r'gfx_[\w-]+\.dll',name) else None
    obj['graphics_layers']=[info(root/f) for f in ('d3d9.dll','dxgi.dll','d3d11.dll','d3d12.dll') if (root/f).is_file()]
    obj['local_assets']=[f for f in ('gfx_hd/index.bin','gfx_hd/w_0ee03349.tex','gfx_sh/3ca97557.vs',
        'gfx_sh/90aab900.ps','acbw.bin','gfx_plug.txt','DataPC_ACFE_Constantinople.forge',
        'DataPC_ACFE_PenroseIsland.forge','DataPC_ACFE_FinalTemple.forge','localization.lang') if (root/f).is_file()]
    obj['limits']='Импорт EXE и файлы на диске не подтверждают активный рендерер, состояние памяти или качество картинки.'
    return obj
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('game',choices=['acb','acr','other'])
    p.add_argument('--dir',type=Path)
    p.add_argument('--exe')
    a=p.parse_args()
    folder,exe,id_=KNOWN.get(a.game,('','',None))
    if a.game=='other' and not(a.dir and a.exe): p.error('other requires --dir and --exe')
    try: print(json.dumps(inspect(a.dir or STEAM/folder,a.exe or exe,id_),ensure_ascii=False,indent=2))
    except (ValueError,OSError,struct.error) as e: p.error(str(e))
