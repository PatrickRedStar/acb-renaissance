"""Собирает типы ресурсов и имена во всех forge Revelations."""
import sys, glob, os, struct, collections, pickle; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool
from forge import entries; from datafile import chunks
from game import G, IDX
def run(p):
    f, e, _ = entries(p); res = []; bad = 0
    for o, i, s in e:
        f.seek(o); raw = f.read(0x1b8 + s)
        if raw[:8] != b"FILEDATA": continue
        try: c = chunks(raw)
        except Exception: bad += 1; continue
        if len(c) < 2: continue
        h, d = c[0][1], c[1][1]; n, = struct.unpack_from("<H", h); q = 0
        for k in range(n):
            rid, sz, _x = struct.unpack_from("<IIH", h, 2 + 10*k)
            if q + 12 > len(d): bad += 1; break
            t, ps, nl = struct.unpack_from("<III", d, q)
            res.append((os.path.basename(p), i, k, rid, t, ps, d[q+12:q+12+min(nl, 100)].decode("latin1"), d[q+12+nl:q+12+nl+120], q, sz))
            q += sz
    return res, bad
if __name__ == "__main__":
    with Pool(12) as P: r = P.map(run, sorted(glob.glob(G + "/*.forge")), 1)
    allr = [x for a, _ in r for x in a]; print("resources", len(allr), "bad", sum(b for _, b in r))
    pickle.dump(allr, open(IDX, "wb"))
    c = collections.Counter(x[4] for x in allr); z = collections.Counter()
    for x in allr: z[x[4]] += x[9]
    for t, n in sorted(c.items(), key=lambda a: -z[a[0]])[:12]:
        ex = [x for x in allr if x[4] == t][:3]
        print(hex(t), n, f"{z[t]/1e6:.0f}MB", [x[6] for x in ex]); 
    for t, n in sorted(c.items(), key=lambda a: -z[a[0]])[:4]:
        x = max((x for x in allr if x[4] == t), key=lambda x: x[9]); print(hex(t), x[6], x[9], x[7].hex(" "))
