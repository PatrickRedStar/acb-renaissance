import sys, pickle, re; sys.path.insert(0, "ai_textures")
import numpy as np; from PIL import Image, ImageDraw; from game import W
meta = pickle.load(open(W + "/meta.pkl", "rb")); L = []
for k, m in meta.items():
    o = np.load(f"{W}/in/{k:08x}.npy"); a = Image.open(f"{W}/final/{m[0]}_{k:08x}.jpg"); lo = np.asarray(a.resize((m[1], m[2]), Image.BOX), np.float32)
    msk = o[..., 3] > 8 if m[3] != 2 else np.ones(lo.shape[:2], bool); g = lambda x: np.abs(np.diff(x.astype(np.float32).mean(-1), axis=1)).mean()
    L.append((float(10*np.log10(65025/max(((lo-o[..., :3])[msk]**2).mean(), 1e-3))) if msk.any() else 99, float(g(lo)/max(g(o[..., :3]), .1)), k, m[0][:-11]))
pickle.dump(L, open(W + "/quality.pkl", "wb")); L.sort()
print("psnr<24:", sum(x[0] < 24 for x in L), " detail kept <50%:", len([x for x in L if x[1] < .5])); print("fabric-like", len(F := [x for x in L if re.search("fabric|cloth|tarp|tent|carpet|flag|banner|sail|curtain|couverture", x[3], re.I)]), [ (round(x[0]),round(x[1],2),x[3]) for x in F[:40]])
print("lost detail:", [(round(x[0]), round(x[1], 2), x[3]) for x in sorted(L, key=lambda x: x[1])[:30]])
pick = L[:4] + sorted(L, key=lambda x: x[1])[:4]; sh = Image.new("RGB", (8*250, 2*265)); d = ImageDraw.Draw(sh)
for i, (p, q, k, n) in enumerate(pick):
    o = Image.fromarray(np.load(f"{W}/in/{k:08x}.npy")[..., :3]); a = Image.open(f"{W}/final/{n}_DiffuseMap_{k:08x}.jpg"); c = min(o.size)//2; x = (o.size[0]-c)//2; y = (o.size[1]-c)//2
    for j, im in enumerate((o.crop((x, y, x+c, y+c)), a.crop((2*x, 2*y, 2*(x+c), 2*(y+c))))): sh.paste(im.resize((246, 246), Image.LANCZOS), (i*250, j*265+16)); d.text((i*250+2, j*265+2), ("orig " if j == 0 else "AI ")+n[:32], fill="white")
sh.save("ai_textures/samples/_worst_rome.png")
