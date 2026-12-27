"""Проверка на КОПИИ: пересобираем одну запись, дописываем в конец, меняем индекс, читаем заново."""
import sys, os, shutil, struct; sys.path.insert(0, "ai_textures")
from tex import G; from forge import entries; from repack import *
src = G + "DataPC_LGS_C04_Galata.forge"; tmp = "/tmp/acb-graphics-lab/rt.forge"; shutil.copyfile(src, tmp)
f, e, _ = entries(tmp); f.seek(0); import mmap
o, i, s = next(t for t in e if t[1] == 0x4e3d2144); f.seek(o); raw = f.read(0x1b8 + s)
old = chunks(raw); p1 = raw.find(MAGIC); new = raw[:p1] + pack(old[0][1]) + pack(old[1][1])
print("head", p1, "span", s, "total read", len(raw), "size field in FILEDATA", [hex(k) for k in range(0, p1-3) if struct.unpack_from("<I", raw, k)[0] == s])
# длина исходной записи = голова + блоки
n1 = struct.unpack_from("<H", raw, p1 + 15)[0]
q = p1
for _ in range(2):
    n, = struct.unpack_from("<H", raw, q + 15); z = [struct.unpack_from("<HH", raw, q + 17 + 4*k)[1] for k in range(n)]; q += 17 + 4*n + sum(z) + 4*n
print("record end", q, "=> span + ", q - s)
with open(tmp, "r+b") as g:
    g.seek(0, 2); no = g.tell(); g.write(new); d = open(tmp, "rb").read(); at = d.find(struct.pack("<QII", o, i, s)); print("index at", hex(at), "unique", d.count(struct.pack("<QII", o, i, s)))
    g.seek(at); g.write(struct.pack("<QII", no, i, len(new) - (q - s)))
f, e, _ = entries(tmp); o, i, s = next(t for t in e if t[1] == 0x4e3d2144); f.seek(o); r = chunks(f.read(s + 0x1b8))
print("ROUNDTRIP OK" if [x[1] for x in r] == [x[1] for x in old] else "MISMATCH"); os.remove(tmp)
