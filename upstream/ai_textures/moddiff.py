import sys, struct, os, collections; sys.path.insert(0, "ai_textures")
from tex import G; from forge import entries; from datafile import chunks; from repack import parse
def tx(p):
    f, e, _ = entries(p); r = {}
    for o, i, s in e:
        f.seek(o); raw = f.read(0x1b8 + s)
        if raw[:8] != b"FILEDATA": continue
        c = chunks(raw)
        if len(c) < 2: continue
        h, d = c[0][1], c[1][1]; q = 0
        for k in range(struct.unpack_from("<H", h)[0]):
            rid, sz, _x = struct.unpack_from("<IIH", h, 2 + 10*k)
            if struct.unpack_from("<I", d, q)[0] == 0xA2B7E917: r[rid] = (i, d[q:q+sz], raw[0x188:0x1b8], s, c[0][0], c[1][0])
            q += sz
    return r, e
for n in ("DataPC_ACFE_PenroseIsland.forge", "DataPC_ACFE_FinalTemple.forge"):
    a, ea = tx(G + n); b, eb = tx("mods/modernday/" + n); print("==", n, "tex", len(a), len(b), "missing", len(a.keys() - b.keys()), "entries", len(ea), len(eb), "missing", len({x[1] for x in ea} - {x[1] for x in eb}))
    ch = collections.Counter(); shown = 0
    for r in a.keys() & b.keys():
        x, y = a[r][1], b[r][1]
        if x == y: continue
        A, B = parse(x), parse(y); ch[(A[1:5], B[1:5])] += 1
        if A[1:3] != B[1:3] and shown < 2:
            shown += 1; o, D = A[0], 0x5A; print(x[12:o].decode(), A[1:], B[1:], "hdr/name size", struct.unpack_from("<I", x, 4)[0], len(x), struct.unpack_from("<I", y, 4)[0], len(y))
            print(" hdr diff", [(hex(k), x[o+k:o+k+4].hex(), y[o+k:o+k+4].hex()) for k in range(2, D, 4) if x[o+k:o+k+4] != y[o+k:o+k+4]])
            print(" tail A", x[o+D+A[5]:].hex(" ")); print(" tail B", y[o+D+B[5]:].hex(" "))
    print(ch.most_common(14))
# таблица имён: чему равен первый uint32 записи
f, e, nm = entries(G + "DataPC_ACFE_PenroseIsland.forge"); f.seek(0); d = open(G + "DataPC_ACFE_PenroseIsland.forge", "rb").read(0x4000); o0 = struct.unpack_from("<Q", d, 0x416+0x48)[0]
for k in range(5):
    off = nm + 0xC0*k; f.seek(off); rec = f.read(0x30); print(k, struct.unpack_from("<I", rec)[0], "entry size", e[k][2], rec[:44].hex(" "))
