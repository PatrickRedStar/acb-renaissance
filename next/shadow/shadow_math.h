/* Чистый расчёт для карты теней солнца. L.xy у предмета и у его тени одинаковы, поэтому предмет нужен только в той клетке,
   которую для этого места выберет шейдер: самой мелкой, где место помещается целиком, а широкой полутени (FAR в sun.hlsl) — в клетке крупнее. */
#ifndef SHADOW_MATH_H
#define SHADOW_MATH_H
#define SH_EDGE .40f       /* запас у края клетки, м: RMAX в soft.hlsl .35 */
#define SH_WIDE 1.18f      /* 1.32*TAN/sin(35°)/FAR: какой ширины клетка нужна на метр высоты предмета над тенью */
typedef struct { float l[3][4], s[4][3], o[4][3]; } ShSun;      /* мир -> оси солнца, масштаб и сдвиг клеток: 0 самая крупная, 3 самая мелкая */
/* l: c84..c86 вершинного шейдера, c: c64..c85 пиксельного. 0 — карта не такая, как ожидаем */
static int shSun(ShSun *q, const float *l, const float (*c)[4]) {
    static const BYTE S[4] = { 18, 19, 16, 14 }, O[4] = { 20, 21, 17, 15 }; memcpy(q->l, l, 48);
    for (int k = 0; k < 4; k++) { memcpy(q->s[k], c[S[k]], 12); memcpy(q->o[k], c[O[k]], 12); if (!(ab(q->s[k][0]) > 1e-4f && ab(q->s[k][0]) < 10 && ab(q->s[k][1]) > 1e-4f && ab(q->s[k][1]) < 10 && q->s[k][2] < 0)) return 0; }      /* глубина растёт от солнца: на этом держится сравнение LESSEQUAL */
    return 1; }
/* Клетки, где нужен шар p, r. high — наибольшая высота предмета над тем, на что падает тень, м */
static int shTiles(const ShSun *q, const float *p, float r, float high) {
    float x[2]; int m = 0; for (int i = 0; i < 2; i++) x[i] = q->l[i][0]*p[0] + q->l[i][1]*p[1] + q->l[i][2]*p[2] + q->l[i][3];
    for (int k = 3; k >= 0; k--) { int in = 1, out = 0; for (int i = 0; i < 2; i++) { float u = x[i]*q->s[k][i] + q->o[k][i], a = ab(q->s[k][i]), R = r*a, E = (r + SH_EDGE)*a + .0022f; out |= u + R < 0 || u - R > 1; in &= u - E > 0 && u + E < 1; }
        if (!out) m |= 1 << k; if (in && 1/ab(q->s[k][0]) >= SH_WIDE*high) break; }
    return m; }
/* Строки «сетка -> клетка k» из строк «сетка -> мир» w. Полточки карты: центр точки i у D3D9 в i, а у выборки в (i + .5)/n */
static void shRows(const ShSun *q, int k, int n, const float *w, float *m) {
    for (int i = 0; i < 3; i++) { float a[4]; for (int j = 0; j < 4; j++) a[j] = q->l[i][0]*w[j] + q->l[i][1]*w[4+j] + q->l[i][2]*w[8+j] + (j == 3 ? q->l[i][3] : 0);
        float g = (i == 2 ? 1 : i ? -2 : 2)*q->s[k][i]; for (int j = 0; j < 4; j++) m[4*i+j] = g*a[j]; m[4*i+3] += i == 2 ? q->o[k][2] : (i ? -1 : 1)*(2*q->o[k][i] - 1 - 1.f/n); }
    m[12] = m[13] = m[14] = 0; m[15] = 1; }
#ifdef PR_SC
#define SH_PROP (1/PR_SC)      /* сетки props хранят метры*PR_SC */
/* Шар вокруг предмета: высота центра над его точкой и радиус, м */
static float shBall(int kind, float *mid) { if (kind >= PR_KINDS) { *mid = (prHung[kind - PR_KINDS].up - prHung[kind - PR_KINDS].down)*.5f; return 1.8f; } *mid = prSize[kind].h*.5f; return prSize[kind].r*1.12f + *mid; }
#endif
#endif
