"""Разбор слепка кадра (gfx_dump): python3 ai_textures/dump.py слепок [регулярка по именам текстур]"""
import re, pickle, sys, struct
meta = pickle.load(open("ai_textures/work_v4/meta.pkl", "rb")); name = lambda k: meta[int(k, 16)][0].replace("_DiffuseMap", "") if int(k, 16) in meta else k; fl = lambda h: struct.unpack(">f", bytes.fromhex(h))[0]
def load(p):
    t = open(p, errors="replace").read(); f = t[t.rfind("=== кадр"):].split("\n"); vc, pc, out = {}, {}, []
    for n, l in enumerate(f):
        m = re.match(r"(vsc|psc) c(\d+) (\w+) (\w+) (\w+) (\w+)", l)
        if m: (vc if m[1] == "vsc" else pc)[int(m[2])] = tuple(map(fl, m.groups()[2:]))
        elif l.startswith("draw"): m = re.search(r"(\d+) vs (\w+) ps (\w+)(.*)", l); out.append(dict(n=n, tri=int(m[1]), vs=m[2], ps=m[3], tex=re.findall(r"s(\w):(\w{8})(\*?)(?:=(\w{8}))?", m[4]), pos=tuple(round(vc[i][3], 2) for i in (8, 9, 10)) if 10 in vc else None, vc=dict(vc), pc=dict(pc)))
    return f, out
if __name__ == "__main__":
    f, o = load(sys.argv[1]); r = re.compile(sys.argv[2] if len(sys.argv) > 2 else ".", re.I); print("вызовов", len(o))
    for d in o:
        ks = [f"s{s}={name(k)}" for s, _, _, k in d["tex"] if k]
        if any(r.search(k) for k in ks): print(d["n"], d["tri"], d["vs"], d["ps"], d["pos"], " ".join(ks)[:200])
