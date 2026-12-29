"""Prefer a repainted height map from gfx_r01, keep gfx_hd as the untouched fallback."""
OLD='o->key = k; o->fr = frameNo; o->t = load(d, q); return o->t; }'
NEW='''o->key = k; o->fr = frameNo;
    char r01[] = "gfx_r01\\\\w_00000000.tex", p[MAX_PATH + 32]; int n = 0; memcpy(r01 + 10, q + 9, 8);
    while (dir[n]) { p[n] = dir[n]; n++; } memcpy(p + n, r01, sizeof r01);
    o->t = load(d, GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES ? q : r01); return o->t; }'''


def apply(g):
    f=g/'walls.h'; s=f.read_text()
    if s.count(OLD)!=1: raise ValueError('Unexpected height map loader')
    f.write_text(s.replace(OLD,NEW))
