"""names.py AI_TEXTURES -> workshop/night/names.json and meta_v4.pkl: texture key -> [name in the game, w, h, format, mips, kind, crc of level 0, archive].
AI_TEXTURES: working folder where export_v4.py and export_v5.py (upstream/ai_textures) left work_v4/meta.pkl and work_v5/meta.pkl. Local only: names out of the game files."""
import json,pickle,shutil,sys
from pathlib import Path
A=Path(sys.argv[1]); N=Path(__file__).resolve().parents[1]/'night'; N.mkdir(exist_ok=True); names={}
for v in(4,5): names|=pickle.loads((A/f'work_v{v}/meta.pkl').read_bytes())
(N/'names.json').write_text(json.dumps({f'{k:08x}':v for k,v in names.items()})); shutil.copyfile(A/'work_v4/meta.pkl',N/'meta_v4.pkl'); print(len(names),'names')
