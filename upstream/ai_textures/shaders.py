"""Шейдеры из оригинальных .forge: сколько их и есть ли среди них те, что игра создаёт (gfx_sh). --write ПАПКА — выгрузить недостающие."""
import sys, os, glob, re, struct, collections; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool
from forge import entries; from datafile import chunks
T = re.compile(rb"\x00\x03[\xfe\xff]\xff")
def fnv(b):
    h = 2166136261
    for c in b: h = (h ^ c)*16777619 & 0xFFFFFFFF
    return h
def cut(d, o):   # байткод SM3 от версии до END, как его меряет прослойка
    s = o + 4; n = len(d)
    while s + 4 <= n and s - o < 60000:
        t, = struct.unpack_from("<I", d, s)
        if t == 0xFFFF: return d[o:s+4]
        s += 4*(1 + (t >> 16 & 0x7FFF) if t & 0xFFFF == 0xFFFE else 1 + (t >> 24 & 15))
def scan(p):
    os.nice(19); out = {}; f, e, _ = entries(p)
    for o, i, s in e:
        f.seek(o); raw = f.read(0x1b8 + s)
        if raw[:8] != b"FILEDATA": continue
        try: c = chunks(raw)
        except Exception: continue
        for _, d in c:
            for m in T.finditer(d):
                b = cut(d, m.start())
                if b and len(b) > 40: out[b] = 1
    return os.path.basename(p), list(out)
if __name__ == "__main__":
    G = os.path.expanduser("~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_sh"); known = {open(f"{G}/{f}", "rb").read() for f in os.listdir(G)}; al = {}
    with Pool(2) as P:
        for n, bs in P.imap_unordered(scan, sorted(glob.glob("backup_brotherhood/*.forge"), key=os.path.getsize, reverse=True), 1):
            for b in bs: al.setdefault(b, set()).add(n)
    print("в архивах разных шейдеров", len(al), "ps", sum(b[2] == 255 for b in al), "vs", sum(b[2] == 254 for b in al), "МБ", round(sum(map(len, al))/1e6, 1)); print("игра создавала", len(known), "из них есть в архивах", len(known & set(al)))
    print("по архивам", collections.Counter(n for v in al.values() for n in v).most_common(8))
    if "--write" in sys.argv:
        D = sys.argv[sys.argv.index("--write")+1]; os.makedirs(D, exist_ok=True); k = 0
        for b in al: 
            if b not in known: open(f"{D}/{fnv(b):08x}.{'ps' if b[2] == 255 else 'vs'}", "wb").write(b); k += 1
        print("выгружено", k)
