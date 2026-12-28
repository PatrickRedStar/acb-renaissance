"""Soft sun shadow on hay. The strand map sits in slot 13, where the shadow's softness map belongs, so sunCut leaves
the hay shader with the game's own four hard samples. Whole hay (nothing cut away) needs no strand map: it only
darkens by the tone, so the last draws of furry() get a shader without it and slot 13 back."""
FLAT='''    if (a[0] == 0xFFFF0300 && at && !used && T < 32 && st & 256) { DWORD D = a[at+1] & 0x7FF; m = at + 4; memcpy(o, a, m*4);
        OP3(2, T | mX, SW(0x20000000 | 220, WW), SW(0x20000000 | 221, XX)) OP3(5, D | mX | mY | mZ, SW(D, XYZW), SW(T, XX)) memcpy(o + m, a + at + 4, (n - at - 4)*4); if (IDirect3DDevice9_CreatePixelShader(d, o, &r)) r = 0; } else
'''
A='    if (a[0] == 0xFFFF0300 && at && !used && T < 32) { DWORD K = 0x20000000 | 220,'
B='    if (hay) { c[0] = -1; '
EDITS=((A,FLAT+A),
 ('== (0x20000800 | st) &&','== (0x20000800 | (st & 15)) &&'),
 (B,B+'IDirect3DPixelShader9 *fs = shellPS(d, ps, 257); if (fs && ripe(fs)) { IDirect3DDevice9_SetTexture(d, 13, ot); for (int i = 0; i < 7; i++) IDirect3DDevice9_SetSamplerState(d, 13, S[i], sv_[i]); IDirect3DDevice9_SetPixelShader(d, fs); }\n        '))
def apply(g):
    f=g/'blades.c'; s=f.read_text()
    for a,b in EDITS:
        if s.count(a)!=1: raise ValueError('Unknown hay code: '+a[:60])
        s=s.replace(a,b)
    f.write_text(s)
