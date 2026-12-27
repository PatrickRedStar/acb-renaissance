"""Пробная конвертация готовых картинок + лист для просмотра. Игру не трогает."""
import sys, os, time, traceback; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool; import build
def t(r):
    try: a = build.make(r); return r, len(a[1]), a[2], None
    except Exception: return r, 0, 0, traceback.format_exc()[-500:]
if __name__ == "__main__":
    from PIL import Image, ImageDraw
    P = lambda r: f"ai_textures/work/out/{r:08x}.png"
    ids = [r for r in build.meta if os.path.exists(P(r)) and time.time() - os.path.getmtime(P(r)) > 3]; t0 = time.time()
    with Pool(6) as p: R = p.map(t, ids)
    bad = [x for x in R if x[3]]; print(len(R), "in", round(time.time()-t0, 1), "s; failed", len(bad))
    for x in bad[:4]: print(build.meta[x[0]], x[3])
    sh = Image.new("RGB", (4*400, 2*420)); d = ImageDraw.Draw(sh)
    for k, x in enumerate([x for x in R if not x[3]][:8]):
        n = build.meta[x[0]][0]; im = Image.open(f"ai_textures/work/final/{n}.jpg"); im.thumbnail((396, 396)); sh.paste(im, (k%4*400, k//4*420+18)); d.text((k%4*400+3, k//4*420+3), n[:50], fill="white")
    sh.save("ai_textures/samples/_city.png")
