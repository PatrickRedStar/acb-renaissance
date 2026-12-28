"""Make the smooth clay pots give way to the game's own pot whenever they cannot be drawn. ACB_POTS=0 leaves every pot to the game."""
from pathlib import Path
EDITS=(
 ('static int potKey(DWORD z)','''enum { PO_FAR, PO_DECL, PO_STATE, PO_MESH, PO_FAIL, PO_N };      /* почему рисует игра: далеко, другой формат, другой проход, сетка не готова, отказ D3D */
static struct { int seen, done, why[PO_N], from; } poN;
static int potRun(void) {      /* раз в 10 с строка журнала, выключатель читается один раз */
    static int on = -1; static DWORD ms; if (on < 0) { char e[4]; DWORD n = GetEnvironmentVariableA("ACB_POTS", e, sizeof e); on = !(n == 1 && e[0] == '0'); ms = GetTickCount(); poN.from = frameNo; Log("POTS on=%d", on); }
    if (GetTickCount() - ms >= 10000) { const int *w = poN.why; Log("POTS frame=%d frames=%d seen=%d replaced=%d far=%d decl=%d state=%d mesh=%d fail=%d", frameNo, frameNo - poN.from, poN.seen, poN.done, w[PO_FAR], w[PO_DECL], w[PO_STATE], w[PO_MESH], w[PO_FAIL]); memset(&poN, 0, sizeof poN); poN.from = frameNo; ms = GetTickCount(); }
    return on; }
static int potGame(int why) { poN.why[why]++; return 0; }
/* Гладкая сетка не совпадает с сеткой игры, поэтому проверка на равенство глубины её сотрёт. */
static int potPass(Dev *d) { DWORD z = 0, w = 0, f = 0; return !IDirect3DDevice9_GetRenderState(d, D3DRS_ZENABLE, &z) && !IDirect3DDevice9_GetRenderState(d, D3DRS_ZWRITEENABLE, &w) && !IDirect3DDevice9_GetRenderState(d, D3DRS_ZFUNC, &f) && z && w && (f == D3DCMP_LESSEQUAL || f == D3DCMP_LESS); }
static int potKey(DWORD z)'''),
 ('if (fr == frameNo) return t; fr = frameNo; BYTE *p;','if (fr == frameNo) return t && frameNo - t->chk <= 240 ? t : 0; fr = frameNo; BYTE *p;'),
 ('if (potOff || !inMain(d) || !potDecl(d) || distOf(d) > POTFAR) return 0; Pot *t = potOf(d, b, mi, nv, s, n); if (!t || !t->cnt) return 0;',
  'if (potOff || !inMain(d) || !potRun()) return 0; poN.seen++; if (!potDecl(d)) return potGame(PO_DECL); if (distOf(d) > POTFAR) return potGame(PO_FAR); if (!potPass(d)) return potGame(PO_STATE); Pot *t = potOf(d, b, mi, nv, s, n); if (!t || !t->cnt) return potGame(PO_MESH);'),
 ('IDirect3DDevice9_SetStreamSource(d, 0, t->v, 0, 24); IDirect3DDevice9_SetStreamSource(d, 1, t->w, 0, 4); IDirect3DDevice9_SetIndices(d, t->i); *r = base(d, D3DPT_TRIANGLELIST, 0, 0, t->nv, 0, t->cnt);',
  '*r = IDirect3DDevice9_SetStreamSource(d, 0, t->v, 0, 24); if (!*r) *r = IDirect3DDevice9_SetStreamSource(d, 1, t->w, 0, 4); if (!*r) *r = IDirect3DDevice9_SetIndices(d, t->i); if (!*r) *r = base(d, D3DPT_TRIANGLELIST, 0, 0, t->nv, 0, t->cnt);'),
 ('if (ib) IDirect3DIndexBuffer9_Release(ib); busy = b0; return 1; }','if (ib) IDirect3DIndexBuffer9_Release(ib); busy = b0; if (*r) return potGame(PO_FAIL); poN.done++; return 1; }'),
)
def apply(g):
    f=g/'pots_game.h'
    s=f.read_text()
    for a,b in EDITS:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:60])
        s=s.replace(a,b)
    f.write_text(s)
