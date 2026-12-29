/* Хвост лошади — ткань в осях мира, точки считает сама игра, и порой он вытягивается за 4 м (журналы: сборка 12c 433 и 427 см, сборка 13 402 и 404 см).
   Общая проверка tear.h видит только верхушку выше 4 м, второй плохой кадр подряд не чинит и говорит лишь о первых 40. Сколько длится всё растяжение, неизвестно: строки TAIL это покажут. */
#define TAIL_MAX 2.f      /* м: настоящий хвост короче */
static int tailBad(const Trn *t) { return t->valid != 0xffff || t->e > TAIL_MAX; }
static int tailIs(Dev *d) {      /* CR_Horse_Hair_Tail_A: в тенях и глубине слот 0, в цвете слот 2 */
    for (int i = 0; i < 3; i += 2) { IDirect3DBaseTexture9 *x = 0; IDirect3DDevice9_GetTexture(d, i, &x); if (!x) continue; DWORD k = HdKey(x); IDirect3DBaseTexture9_Release(x); if (k == 0xe0db739e) return 1; }
    return 0; }
/* Как trMatch, но хватает трёх мест: за два кадра лошадь уходит, и у корня совпадает меньше точек */
static int tailNear(const Trn *t, const Trn *q) { int first = -1, hits = 0, spread = 0;
    for (int i = 0; i < 16; i++) if ((t->valid >> i & 1) && trD(t->p[i], q->p[i]) < 1.f) { if (first < 0) first = i; if (trD(t->p[i], t->p[first]) > .05f) spread = 1; hits++; }
    return hits >= 3 && spread; }
/* Целая поза этого же хвоста не старше двух кадров. Кадр, где был испорчен хоть один такой хвост, пропускаем: уцелеть мог только соседний */
static void tailFix(Trn *t) {
    static int fixed, hidden; trAll++; trBad++;
    for (int age = 1; age <= 2 && !t->use; age++) { int s = (frameNo + 3 - age) % 3, sure = 1; Trn *old = 0;
        for (int i = 0; i < trCount[s]; i++) { Trn *q = &trT[s][i]; if (q->ib != t->ib || q->nv != t->nv || q->n != t->n) continue;
            if (tailBad(q)) { sure = 0; break; } if (!tailNear(t, q)) continue;
            if (old) for (int j = 0; j < 16; j++) if (trD(q->p[j], old->p[j]) > .001f) sure = 0;
            old = q; }
        if (sure && old && old->vb != t->vb) t->use = old; }
    t->hide = !t->use; int n = t->use ? ++fixed : ++hidden;
    if (n <= 20 || n % 100 == 0) Log("TAIL frame=%d span_cm=%d mask=%x %s=%d", frameNo, (int)(t->e*100), t->valid, t->use ? "fixed" : "hidden", n); }
