import sys, struct, os, io, zlib; sys.path.insert(0, "ai_textures")
from tex import T, G, payload, hdr; from repack import *; from forge import entries; from PIL import Image, ImageDraw
# 1. какая контрольная сумма у блоков
f, e, _ = entries(G + "DataPC_ACFE_Constantinople.forge"); o, i, s = e[3]; f.seek(o); raw = f.read(0x1b8 + s)
p = raw.find(MAGIC) + 8; ver, al, a, b, n = struct.unpack_from("<HBHHH", raw, p); q = p + 9 + 4*n; c = struct.unpack_from("<H", raw, p + 11)[0]
want, = struct.unpack_from("<I", raw, q); blk = raw[q+4:q+4+c]
print("crc want", hex(want), "adler0", hex(zlib.adler32(blk, 0)), "adler1", hex(zlib.adler32(blk)), "crc32", hex(zlib.crc32(blk)))
# 2. где заканчивается запись и что вне блоков
print("entry span", s, "raw head", 0x1b8, "first magic", raw.find(MAGIC))
end = p; m2 = raw.find(MAGIC, q); print("second magic", hex(m2))
# 3. образцы
os.makedirs("ai_textures/samples", exist_ok=True)
names = ["CC_U_Ezio_Cloth_Top_2_Mediterranian_Cobalt_DiffuseMap", "ACB_RMA_All_Roof_Elements_01A_DiffuseMap", "CON_All_Ground_StoneBroken_DiffuseMap", "lgs_c04_DenEntranceGateWall_DiffuseMap"]
names += [x[6] for x in T if "ezio" in x[6].lower() and ("head" in x[6].lower() or "face" in x[6].lower()) and x[6].endswith("DiffuseMap")][:1] + [x[6] for x in T if x[0].endswith("Constantinople.forge") and x[6].startswith("CON_") and "Wall" in x[6] and x[6].endswith("DiffuseMap") and hdr(x)[0] == 512][:1]
sh = Image.new("RGB", (3*420, 2*440), "black"); dr = ImageDraw.Draw(sh)
for k, nme in enumerate(names):
    x = next(t for t in T if t[6] == nme); r = payload(x); b, w, h, fmt, mips, size = parse(r)
    im = Image.open(io.BytesIO(dds(w, h, mips, FOURCC[fmt], r[b+D:b+D+size]))).convert("RGB"); im.save(f"ai_textures/samples/{nme}.png")
    im.thumbnail((416, 416)); sh.paste(im, (k%3*420, k//3*440 + 18)); dr.text((k%3*420+4, k//3*440+3), f"{nme} {w}x{h}", fill="white"); print(nme, w, h, fmt, mips, size, "tail", r[b+D+size:].hex(" ")[:80])
sh.save("ai_textures/samples/_sheet.png")
