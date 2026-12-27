"""Карта и значки, улучшенные раньше только в .forge, -> файлы HD-слоя. Архивы игры остаются оригинальными (с увеличенными игра вылетает)."""
import pickle, os, struct, sys, glob, zlib, numpy as np; sys.path.insert(0, 'ai_textures')
from multiprocessing import Pool
from forge import entries; from datafile import chunks; from repack import parse, D
L = lambda p: pickle.load(open(p, "rb")); W = "ai_textures/"
new = L(W+'work_v3/new.pkl')
OUT = "gfx/hd"; have = {f[:8] for f in os.listdir(OUT)}; ix = dict(struct.iter_unpack("<2I", open(OUT+"/index.bin", "rb").read())); n0 = len(ix)
size = lambda w, h, mips, bs: sum(((max(w >> i, 1)+3)//4)*((max(h >> i, 1)+3)//4)*bs for i in range(mips))
need = {k for k in new if f"{k:08x}" not in have}
FCC = {0: struct.pack("<I", 21), 2: b"DXT1", 3: b"DXT1", 4: b"DXT3", 5: b"DXT5"}
def half(d, w, h):   # вдвое меньше, цвет взвешен прозрачностью, чтобы не было каймы
    a = np.frombuffer(d, np.uint8).reshape(h, w, 4).astype(np.float32); a[..., :3] *= a[..., 3:]/255; b = a.reshape(h//2, 2, w//2, 2, 4).mean((1, 3))
    raw = np.frombuffer(d, np.uint8).reshape(h//2, 2, w//2, 2, 4).astype(np.float32).mean((1, 3))[..., :3]; al = b[..., 3:]; b[..., :3] = np.where(al > 0, b[..., :3]*255/np.maximum(al, 1e-6), raw)
    return np.clip(b + .5, 0, 255).astype(np.uint8).tobytes()
def keys(path):   # ключ картинки в игре = crc уровня 0; берётся из оригинального архива
    out = {}; f, e, _ = entries(path)
    for o, i, s in e:
        f.seek(o); raw = f.read(0x1b8 + s)
        if raw[:8] != b"FILEDATA": continue
        c = chunks(raw)
        if len(c) != 2: continue
        h, d = c[0][1], c[1][1]; q = 0
        for r in range(struct.unpack_from("<H", h)[0]):
            sz, = struct.unpack_from("<I", h, 6 + 10*r); res = d[q:q+sz]; q += sz
            if res[:4] == b"\x17\xe9\xb7\xa2" and (k := zlib.crc32(res)) in need:
                b, w, hh, fmt, m, size = parse(res); n = w*hh*4 if fmt == 0 else ((w+3)//4)*((hh+3)//4)*(8 if fmt in (2, 3) else 16); out[k] = (zlib.crc32(res[b+D:b+D+n]), w, hh, fmt)
    return out
if __name__ == "__main__":
    orig = {}
    with Pool(5) as P: [orig.update(r) for r in P.imap_unordered(keys, sorted(glob.glob("backup_brotherhood/*.forge"), key=os.path.getsize, reverse=True))]
    print("нужно", len(need), "найдено в оригиналах", len(orig)); done, skip, clash = 0, {}, 0
    for k in sorted(need & set(orig)):
        c, w, h, f = orig[k]; d, mips, z = new[k]
        if f not in (0, 2, 3, 4, 5) or min(w, h) < 8 or f == 0 and max(w, h) > 64: skip[f] = skip.get(f, 0) + 1; continue          # что умеет слой, см. TexUnlock в gfx/d3d9.c
        if c in ix: clash += 1; continue
        W2, H2 = w*z, h*z
        if f == 0:
            assert len(d) >= W2*H2*4, (k, w, h, mips, z, len(d)); d, mips = d[:W2*H2*4], 1
            if z == 4: d = half(d, W2, H2); W2 //= 2; H2 //= 2      # значок на экране около 55 точек: 128 без мипов рябит
        else: assert len(d) == size(W2, H2, mips, 8 if f in (2, 3) else 16), (k, w, h, f, mips, z, len(d))
        open(f"{OUT}/{k:08x}.tex", "wb").write(b"HD01" + struct.pack("<2I4sI", W2, H2, FCC[f], mips) + d); ix[c] = k; done += 1
    open(OUT+"/index.bin", "wb").write(b"".join(struct.pack("<2I", *t) for t in sorted(ix.items())))
    print("перенесено", done, "уже с ключом", clash, "пропущено по формату", skip, "ключей", n0, "->", len(ix))
