import sys, pickle; sys.path.insert(0, "ai_textures")
import numpy as np; from PIL import Image, ImageDraw
W = "ai_textures/work"; meta = pickle.load(open(W + "/meta.pkl", "rb"))
N = ["CON_SophiaShop_CourtYard_01", "CON_Hip_ObelisqueTheo", "CON_TOP_GroundPebbles", "CON_P_Paint", "GEN_Vegetation_LEAFS"]
sh = Image.new("RGB", (5*320, 3*335)); d = ImageDraw.Draw(sh)
for k, n in enumerate(N):
    r = next(r for r in meta if meta[r][0] == n + "_DiffuseMap"); o = np.load(f"{W}/in/{r:08x}.npy"); a = o[..., 3]
    print(n, meta[r][1:], "alpha min/mean/max", a.min(), round(a.mean(), 1), a.max(), "std of neighbour diff", round(float(np.abs(np.diff(a.astype(int), axis=1)).mean()), 1), "unique", len(np.unique(a)))
    for j, im in enumerate((Image.fromarray(o[..., :3]), Image.open(f"{W}/final/{meta[r][0]}.jpg"), Image.fromarray(a))):
        sh.paste(im.convert("RGB").resize((316, 316)), (k*320, j*335+16)); d.text((k*320+3, j*335+2), f"{n[:32]} " + ("orig", "AI", "orig alpha")[j], fill="white")
sh.save("ai_textures/samples/_worst.png")
