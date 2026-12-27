import sys, collections, re; sys.path.insert(0,"ai_textures")
from tex import T, hdr
ENV=re.compile(r"^(RMA|GEN|AC1|AC2|VPA|VPR|LGS\d*|EXO\d*|SPN|FIR|VEN|PJT)_",re.I)
NO=re.compile(r"light ?map|sky|cloud|gfx|fog|smoke|fire(?!nze)|glow|noise|flare|water|ocean|shadow|cookie|gobo|_spot_|_test_|ultralow|reticule|losenge|logo|_cr_|horse|animus|hud|font",re.I)
ok=lambda x: x[6].endswith("DiffuseMap") and hdr(x)[3] in(2,3,5) and min(hdr(x)[:2])>=256 and max(hdr(x)[:2])<=1024 and ENV.match(x[6]) and not NO.search(x[6])
C=[x for x in T if ok(x)]
