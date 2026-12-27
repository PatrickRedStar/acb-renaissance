/* Хвост полосой на один кадр (находки/1227-2145). Буферы меняются по кругу.
   Только при однозначном совпадении уцелевших точек берём предыдущий кадр.
   История принадлежит потоку рисования, рабочие потоки ведут только журнал Lock. */
#include <smmintrin.h>
#define TRN 96
#define TRU 1024
typedef HRESULT (WINAPI *VLk)(IDirect3DVertexBuffer9 *, UINT, UINT, void **, DWORD);
typedef struct { DWORD vb; UINT o, n, tick; } TrUpload;
static CRITICAL_SECTION trL;
static TrUpload trU[TRU];
static UINT trTick;
static VLk vl0;
static void **trSlot;
static UINT trHash(DWORD v, UINT o) { return ((v >> 4) ^ (o >> 3)*2654435761u) & (TRU - 1); }
static HRESULT WINAPI VLockT(IDirect3DVertexBuffer9 *v, UINT o, UINT n, void **p, DWORD f) {
    VLk lock = __atomic_load_n(&vl0, __ATOMIC_ACQUIRE);
    if (!(f & D3DLOCK_NOOVERWRITE) || (f & D3DLOCK_READONLY)) return lock(v, o, n, p, f);
    UINT tick = __atomic_load_n(&trTick, __ATOMIC_RELAXED);
    HRESULT hr = lock(v, o, n, p, f);
    if (SUCCEEDED(hr)) {
        EnterCriticalSection(&trL);
        if (tick == __atomic_load_n(&trTick, __ATOMIC_RELAXED))
            trU[trHash((DWORD)v, o)] = (TrUpload){ (DWORD)v, o, n, tick };
        LeaveCriticalSection(&trL);
    }
    return hr;
}
/* DXVK: одна таблица методов. Оригинал остаётся доступен даже потоку, уже
   вошедшему в старую DLL. При откате снимаем только собственный перехват. */
static void trHook(IDirect3DVertexBuffer9 *v) {
    if (trSlot) return;
    void **slot = (void **)&v->lpVtbl->Lock;
    VLk lock = __atomic_load_n(&vl0, __ATOMIC_ACQUIRE);
    if (!lock) {
        lock = (VLk)*slot;
        __atomic_store_n(&vl0, lock, __ATOMIC_RELEASE);
    }
    DWORD old;
    if (*slot == (void *)lock && VirtualProtect(slot, sizeof *slot, PAGE_EXECUTE_READWRITE, &old)) {
        if (InterlockedCompareExchangePointer(slot, (void *)VLockT, (void *)lock) == (void *)lock) trSlot = slot;
        VirtualProtect(slot, sizeof *slot, old, &old);
    }
}
typedef struct Trn {
    IDirect3DVertexBuffer9 *vb;
    IDirect3DIndexBuffer9 *ib;
    UINT o, nv, n, valid;
    float p[16][3], e;
    struct Trn *use;
} Trn;
static Trn trT[2][TRN];
static int trCount[2], trBad, trFix, trFar, trNo, trAll, trEmpty, trFailed;
static void trDrop(int k) {
    while (trCount[k]) {
        Trn *t = &trT[k][--trCount[k]];
        IDirect3DVertexBuffer9_Release(t->vb);
        IDirect3DIndexBuffer9_Release(t->ib);
    }
}
static void trNext(void) {
    __atomic_add_fetch(&trTick, 1, __ATOMIC_RELAXED);
    trDrop(frameNo & 1);   /* после ++frameNo: освобождаем позапрошлый кадр */
    if (!(frameNo % 3600)) Log("ткань с начала: проверено %d, подозрительных %d, замен %d, без точек %d, прыжков %d, чужой размер %d, отказов чтения %d",
        trAll, trBad, trFix, trEmpty, trFar, trNo, trFailed);
}
static void trClear(void) {
    DWORD old;
    if (trSlot && VirtualProtect(trSlot, sizeof *trSlot, PAGE_EXECUTE_READWRITE, &old)) {
        InterlockedCompareExchangePointer(trSlot, (void *)vl0, (void *)VLockT);
        VirtualProtect(trSlot, sizeof *trSlot, old, &old);
        trSlot = 0;
    }
    EnterCriticalSection(&trL);
    __atomic_add_fetch(&trTick, 3, __ATOMIC_RELAXED);
    memset(trU, 0, sizeof trU);
    LeaveCriticalSection(&trL);
    trDrop(0); trDrop(1);
}
/* По одной позиции из 16 участков. В памяти WC берём выровненные 16 байт
   потоковым чтением, не выходя даже на краях за границы Lock. */
__attribute__((target("sse4.1"))) static void trLook(Trn *t, const BYTE *a) {
    float lo[3] = { 1e5f, 1e5f, 1e5f }, hi[3] = { -1e5f, -1e5f, -1e5f };
    t->valid = 0; t->e = 0;
    for (UINT i = 0; i < 16; i++) {
        UINT idx = i*(t->nv - 1)/15;
        const BYTE *src = a + idx*24;
        __m128i x;
        if (!((DWORD)src & 15)) x = _mm_stream_load_si128((__m128i *)src);
        else if (((DWORD)src & 15) == 8 && idx)
            x = _mm_alignr_epi8(_mm_stream_load_si128((__m128i *)(src + 8)), _mm_stream_load_si128((__m128i *)(src - 8)), 8);
        else x = _mm_loadu_si128((const __m128i *)src);
        float p[4]; _mm_storeu_ps(p, _mm_castsi128_ps(x));
        int j = 0;
        while (j < 3 && p[j] > -1e5f && p[j] < 1e5f) j++;
        if (j != 3) continue;
        t->valid |= 1u << i;
        for (j = 0; j < 3; j++) {
            t->p[i][j] = p[j];
            if (p[j] < lo[j]) lo[j] = p[j];
            if (p[j] > hi[j]) hi[j] = p[j];
        }
    }
    for (int j = 0; j < 3; j++) if (hi[j] - lo[j] > t->e) t->e = hi[j] - lo[j];
}
static float trD(const float *a, const float *b) {
    float m = 0;
    for (int j = 0; j < 3; j++) { float q = a[j] - b[j]; if (q < 0) q = -q; if (q > m) m = q; }
    return m;
}
/* Несколько уцелевших вершин в своих местах. Схлопнувшийся конец,
   попавший в одну точку у соседней лошади, не считается совпадением. */
static int trMatch(const Trn *t, const Trn *prev) {
    int first = -1, hits = 0, spread = 0;
    for (int i = 0; i < 16; i++) if ((t->valid & (1u << i)) && trD(t->p[i], prev->p[i]) < 1.f) {
        if (first < 0) first = i;
        if (trD(t->p[i], t->p[first]) > .05f) spread = 1;
        hits++;
    }
    return hits >= 4 && spread;
}
static void trCheck(Trn *t) {
    trAll++;
    if (!t->valid) {   /* постоянные NaN не должны забить журнал первых разрывов */
        if (++trEmpty <= 4) Log("ткань без целых точек: вершин %d, треуг %d, без подмены", t->nv, t->n);
        return;
    }
    int prev = (frameNo & 1) ^ 1, bad = t->valid != 0xffff || t->e > 4.f, ambiguous = 0, seen = 0;
    Trn *old = 0;
    for (int i = 0; i < trCount[prev]; i++) {
        Trn *q = &trT[prev][i];
        if (q->ib != t->ib || q->nv != t->nv || q->n != t->n) continue;
        seen = 1;
        /* Если один экземпляр уже был испорчен, единственным целым
           может оказаться сосед. Так же осторожно с крупной сеткой. */
        if (q->valid != 0xffff || q->e > 4.f) { ambiguous = 1; continue; }
        if (!trMatch(t, q)) continue;
        if (old) {   /* один и тот же объект в нескольких проходах */
            for (int j = 0; j < 16; j++) if (trD(q->p[j], old->p[j]) > .001f) ambiguous = 1;
        }
        old = q;
    }
    EnterCriticalSection(&trL);
    TrUpload up = trU[trHash((DWORD)t->vb, t->o)];
    LeaveCriticalSection(&trL);
    UINT age = __atomic_load_n(&trTick, __ATOMIC_RELAXED) - up.tick;
    int known = up.vb == (DWORD)t->vb && up.o == t->o && age <= 2;
    if (known && up.n && up.n != t->nv*24 && trNo++ < 20)
        Log("ткань: вершин %d, Lock %d байт, давность %d", t->nv, up.n, age);
    if (!bad) {
        if (seen && !old && !ambiguous && trFar++ < 20) Log("ткань прыгнула: вершин %d, без подмены", t->nv);
    } else {
        if (old && !ambiguous && old->vb != t->vb && old->e > .05f && old->e < 2.5f) t->use = old;
        if (++trBad <= 40 || trBad % 500 == 0 || (t->use && trFix < 40))
            Log("ткань рвётся: вершин %d, треуг %d, размах %d см, маска %x, Lock %d байт, давность %d, VB %x+%d, кандидат %x+%d",
                t->nv, t->n, (int)(t->e*100), t->valid, known ? (int)up.n : -1, known ? (int)age : -1,
                t->vb, t->o, t->use ? t->use->vb : 0, t->use ? t->use->o : 0);
    }
}
static Trn *tear(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    if (b || mi || s || nv < 16 || nv > 1500 || nv == 149) return 0; /* в т.ч. флаг 25 м */
    IDirect3DVertexBuffer9 *v = 0;
    IDirect3DIndexBuffer9 *ib = 0;
    UINT o, st;
    if (IDirect3DDevice9_GetStreamSource(d, 0, &v, &o, &st) || !v) return 0;
    D3DVERTEXBUFFER_DESC e;
    DWORD usage = D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY;
    if (st != 24 || o > 0x400000 - nv*24 || IDirect3DVertexBuffer9_GetDesc(v, &e) ||
        e.Size != 0x400000 || (e.Usage & usage) != usage || IDirect3DDevice9_GetIndices(d, &ib) || !ib) goto out;
    int cur = frameNo & 1;
    Trn *t;
    for (int i = 0; i < trCount[cur]; i++) {
        t = &trT[cur][i];
        if (t->vb == v && t->o == o && t->ib == ib && t->nv == nv && t->n == n) {
            IDirect3DVertexBuffer9_Release(v); IDirect3DIndexBuffer9_Release(ib);
            return t->use ? t : 0;
        }
    }
    if (trCount[cur] == TRN) goto out;
    trHook(v);
    BYTE *a;
    HRESULT hr = IDirect3DVertexBuffer9_Lock(v, o, nv*24, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE);
    if (hr) {
        if (++trFailed <= 4) Log("ткань: отказ чтения WRITEONLY %x", hr);
        goto out;
    }
    t = &trT[cur][trCount[cur]];
    t->vb = v; t->ib = ib; t->o = o; t->nv = nv; t->n = n; t->use = 0;
    trLook(t, a);
    if (IDirect3DVertexBuffer9_Unlock(v)) goto out;
    trCount[cur]++;  /* оставляем обе ссылки Get до trDrop */
    trCheck(t);
    return t->use ? t : 0;
out:
    if (ib) IDirect3DIndexBuffer9_Release(ib);
    IDirect3DVertexBuffer9_Release(v);
    return 0;
}
