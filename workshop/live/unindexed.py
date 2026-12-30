"""unindexed.py ПАПКА: убрать карты, которых нет в индексе игры (модуль их никогда не грузит) → рядом в unindexed/"""
import struct,os,sys,shutil; from pathlib import Path
t={k for _,k in struct.iter_unpack('<II',Path((os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_hd/index.bin').read_bytes())}
d=Path(sys.argv[1]); o=d.parent/'unindexed'; o.mkdir(exist_ok=True); n=0
for p in d.glob('*.tex'):
    if int(p.name.removeprefix('w_')[:8],16) not in t: shutil.move(p,o/p.name); n+=1
print('убрано',n)
