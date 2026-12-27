import pickle, struct, collections, sys, os, io; sys.path.insert(0, "ai_textures")
from forge import entries; from datafile import chunks
from PIL import Image
from game import G, IDX
T = [x for x in pickle.load(open(IDX, "rb")) if x[4] == 0xA2B7E917]
def hdr(x): return struct.unpack_from("<5I", x[7], 10)     # w,h,depth,fmt,?
def payload(x):
    f, e, _ = entries(G + x[0]); o, _, s = next(t for t in e if t[1] == x[1]); f.seek(o)
    d = chunks(f.read(0x1b8 + s))[1][1]; return d[x[8]:x[8] + x[9]]
if __name__ == "__main__":
    u = {x[3]: x for x in T}; print("uniq", len(u))
    print("fmt", collections.Counter(hdr(x)[3] for x in u.values()).most_common())
    print("size", collections.Counter(hdr(x)[:2] for x in u.values()).most_common(22))
    print("copies per id max", max(collections.Counter(x[3] for x in T).values()))
    print("suffix", collections.Counter(x[6].rsplit("_", 1)[-1] for x in u.values()).most_common(25))
    for w in ("Ezio", "Roof", "Wall", "Ground"):
        for x in sorted((x for x in u.values() if w.lower() in x[6].lower()), key=lambda x: -x[9])[:6]: print(w, x[6], hdr(x), x[9], x[0], hex(x[1]))
    for want in (0, 3, 5, 6):
        y = next((x for x in u.values() if hdr(x)[3] == want and hdr(x)[0] == 512), None)
        if y:
            p = payload(y); w, h = hdr(y)[:2]; i = 12 + len(y[6]); print("FMT", want, y[6], w, h, "payload", len(p), "nominal", w*h, w*h//2)
            for k in range(0, 0xc0, 16): print(f"{k:03x}", p[i+k:i+k+16].hex(" "))
