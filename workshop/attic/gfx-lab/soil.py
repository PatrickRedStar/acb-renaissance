"""gfx/soil_keys.h: земля, где трава может расти отдельными травинками. Всё прочее в паре с травой считается твёрдым полом."""
import re,sys; sys.path.insert(0,'ai_textures'); import dump
A=re.compile(r'Sand|Dirt|Mud|Path|Field|Moss|Leaves|Pebble|Old_?Ground|TilingGround|Tiling_Ground|_Ground_01|Crater|Grass|Veg|Hay|Bush|Plant|Leaf',re.I); B=re.compile(r'Floor|Tile|Pav|Road|Step|Bric|Marble|Stone|Rock|Wood|Puddle|Fabric|Coulisse|Character|Wall|Normal|Sandal|Cement|Church|LGS301|LGS02',re.I)
o=sorted((k,v[0]) for k,v in dump.meta.items() if A.search(v[0]) and not B.search(v[0]))
open('gfx/soil_keys.h','w').write('/* собрано gfx/soil.py */\nstatic const DWORD SOIL[] = { '+', '.join(f'0x{k:08x}' for k,_ in o)+' };\n'); print(len(o),', '.join(n.replace('_DiffuseMap','') for _,n in o))
