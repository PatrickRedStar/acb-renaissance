import sys, collections; sys.path.insert(0, "ai_textures")
from forge import entries; from datafile import chunks
f, e, _ = entries(sys.argv[1]); t = collections.Counter(); err = collections.Counter(); al = collections.Counter()
for o, i, s in e[3:203]:
    f.seek(o); raw = f.read(s + 0x1b8 + 64)
    try: c = chunks(raw[:0x1b8 + s])
    except Exception as x: err[str(x)[:60]] += 1; continue
    al[tuple(a for a, _ in c)] += 1
print(al, err)
f.seek(e[3][0]); c = chunks(f.read(e[3][2] + 0x1b8))
for a, d in c:
    print("chunk", a, len(d))
    for k in range(0, min(len(d), 0x180), 16): print(f"{k:04x}", d[k:k+16].hex(" "), "".join(chr(x) if 32 <= x < 127 else "." for x in d[k:k+16]))
