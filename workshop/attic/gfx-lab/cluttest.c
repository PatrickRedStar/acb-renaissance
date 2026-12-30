/* Проверка «кустик на дороге»: участок 16x16 м, слева трава, справа щебень, прямой и повёрнутый. Сборка и запуск: gfx/cluttest.sh */
#define DllMain DM
#include "blades.c"
#undef DllMain
static HANDLE out; static int bad_; static void Pr(const char *f, ...) { char b[300]; DWORD w; va_list a; va_start(a, f); int n = wvsprintfA(b, f, a); va_end(a); b[n++] = '\n'; WriteFile(out, b, n, &w, 0); }
static void want(const char *n, int a, int b) { if (a != b) { bad_ = 1; Pr("ОШИБКА %s: %d вместо %d", n, a, b); } }
static BYTE mem[RING*sizeof(V)]; static HRESULT WINAPI lk(IDirect3DVertexBuffer9 *t, UINT o, UINT n, void **p, DWORD f) { *p = mem + o; return 0; } static HRESULT WINAPI ul(IDirect3DVertexBuffer9 *t) { return 0; }
static void plant(int i, Patch *p, int L) { for (int y = 0; y < (int)(16/CS[L]); y++) for (int x = 0; x < (int)(16/CS[L]); x++) { UINT h = cellH(i + 1, x, y, L); Cell *c = &Ce[h % NC]; while (c->p) c = &Ce[++h % NC]; c->p = i + 1; c->l = (short)L; c->x = (short)x; c->y = (short)y; grow(c, p, 0, 1); } }
void start(void) {
    out = CreateFileA("out.txt", GENERIC_WRITE, 1, 0, 2, 0, 0); static IDirect3DVertexBuffer9Vtbl vt; static IDirect3DVertexBuffer9 vb; vt.Lock = lk; vt.Unlock = ul; vb.lpVtbl = &vt; ring = &vb;
    static V v[2][4]; static WORD ix[6] = { 0, 1, 2, 1, 3, 2 }; static const float I[12] = { 1,0,0,0, 0,1,0,0, 0,0,1,0 }, R[12] = { 0,-1,0,300, 1,0,0,40, 0,0,1,-5 };
    for (int j = 0; j < 2; j++) { for (int i = 0; i < 4; i++) { v[j][i].p[0] = i & 1 ? 16.f : 0; v[j][i].p[1] = i & 2 ? 16.f : 0; v[j][i].n = (i & 1 ? 0u : 255u) << 24 | 0xFF7F7F; }
        Patch *p = &Pt[3 + j]; p->v = v[j]; p->ix = ix; p->n = 2; p->nv = 4; p->hi[0] = p->hi[1] = 16; memcpy(p->W, j ? R : I, 48); }
    want("клеток ещё нет", cellRoad(2, 2, 0), -1); plant(3, &Pt[3], 1); want("трава, крупная клетка", cellRoad(2, 2, 0), 0); want("щебень, крупная клетка", cellRoad(14, 2, 0), 1); plant(3, &Pt[3], 0);
    want("трава", cellRoad(2, 2, 0), 0); want("щебень", cellRoad(14, 2, 0), 1); want("щебень у края", cellRoad(9.5f, 7.3f, 0), 1); want("трава у края", cellRoad(6.3f, 7.3f, 0), 0); want("мимо участка", cellRoad(-1, 2, 0), -1); want("этажом выше", cellRoad(14, 2, 9), -1);
    plant(4, &Pt[4], 0); want("поворот: трава", cellRoad(300 - 5, 40 + 2, -5), 0); want("поворот: щебень", cellRoad(300 - 5, 40 + 14, -5), 1);
    int g = 0, r = 0; for (int i = 0; i < 64; i++) for (int k = 0; k < 64; k++) { float x = (i + .5f)*.25f, y = (k + .5f)*.25f; int q = cellRoad(x, y, 0); if (x < 5) g += q; if (x > 11) r += q; }      /* между ними край: он нарочно неровный */ want("дорога в траве", g, 0); want("дорога на щебне", r, 20*64);
    frameNo = 1000; want("сразу на дороге", (int)(sunk(14, 3, 0)*100), 100); want("сразу в траве", (int)(sunk(3, 3, 0)*100), 0);
    want("над дорогой в том же кадре", sunk(14, 3, 9) == 0, 1);
    want("под мостом нет пробы", cellRoad(14, 3, 1.5f), -1);
    want("край слева от нуля", roadPart(-1e-8f, -1e-8f), 63);
    Pt[5] = Pt[3]; Pt[5].W[11] = .6f; plant(5, &Pt[5], 0);
    Cell *top = &Ce[cellH(6, 3, 0, 0) % NC]; while (top->p != 6 || top->x != 3 || top->y) top = &Ce[(top-Ce+1)%NC];
    grow(top, &Pt[5], 1, 1);
    want("верхний газон", cellRoad(14, 3, .6f), 0); want("нижняя дорога", cellRoad(14, 3, 0), 1);
    Al[0].pave = 1; Bl.a = &Al[0]; Bl.b = &Al[1];
    grow(top, &Pt[5], 0, 1); want("плиты после газона", cellRoad(14, 3, .6f), 1);
    grow(top, &Pt[5], 0, 2); want("плиты, обратный слой", cellRoad(14, 3, .6f), 0);
    Bl.a = Bl.b = 0;
    top->rz[roadPart(14/4.f, 3/4.f)] = 0; want("дырка в верхнем участке", cellRoad(14, 3, .6f), 1);
    float k = sunk(200, 200, 0); want("неизвестно — стоит", (int)(k*100), 0); for (int i = 0; i < 1024; i++) if (Clu[i].x == 1600 && Clu[i].y == 1600) Clu[i].on = 1;
    float was = 0; int up = 0; for (int i = 0; i < 70; i++) { frameNo++; k = sunk(200, 200, 0); if (k < was || k - was > .02f) up++; was = k; want("второй раз в том же кадре", sunk(200, 200, 0) == k, 1); } want("уходит плавно", up, 0); want("ушёл", (int)(k*100), 100);
    Pr(bad_ ? "провал" : "дожили"); ExitProcess(bad_); }
