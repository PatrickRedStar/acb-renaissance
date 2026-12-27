"""Пробная сборка на уже готовых текстурах + лист для просмотра. Игру не трогает."""
import sys, os, time; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool; import build_acb as B; from PIL import Image, ImageDraw
if __name__ == "__main__":
    P = lambda k: f"{B.W}/out/{k:08x}.png"; ids = [k for k in B.meta if os.path.exists(P(k)) and time.time() - os.path.getmtime(P(k)) > 4][:72]
    with Pool(4) as p: R = p.map(B.make, ids)
    print("converted", len(R)); sh = Image.new("RGB", (5*320, 3*340)); d = ImageDraw.Draw(sh)
    for n, k in enumerate(ids[::max(1, len(ids)//15)][:15]):
        m = B.meta[k]; im = Image.open(f"{B.W}/final/{m[0]}_{k:08x}.jpg"); im.thumbnail((316, 316)); sh.paste(im, (n%5*320, n//5*340+18)); d.text((n%5*320+2, n//5*340+3), m[0][:-11][:44], fill="white")
    sh.save("ai_textures/samples/_rome.png")
