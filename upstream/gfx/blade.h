/* ---- одна травинка: рост, наклон, цвет. Отдельно от grow(), чтобы край дороги можно было нарисовать без игры: gfx/bladetest.c, ai_textures/grassedge.py ---- */
typedef struct { float h, ln, br, root, mid; int dry; } Bld;
static float edgeN(float x, float y) { return .22f*(.6f*sinf_(x*5.1f + 1.9f*sinf_(y*3.3f)) + .4f*sinf_(y*7.3f + 2.1f*sinf_(x*4.7f))); }      /* край травы у дороги рваный: доля травы гуляет пятнами в полметра-метр, в среднем её столько же */
static float edgeG(float g, float x, float y) { float k = 4*g*(1 - g); return k > 0 ? g + edgeN(x, y)*k : g; }
static void blade(Bld *b, float x, float y, float g, float cl, float hg, float root, float mid) {   /* g — доля травы, 1 посреди газона; cl — кочки */
    float e = (g - .5f)*2.5f, t; e = e < 0 ? 0 : e > 1 ? 1 : e; e = e*e*(3 - 2*e); b->h = hg*(.45f + .75f*rnd())*(.55f + .45f*g)*(.6f + .75f*cl)*(.55f + .45f*e); b->ln = b->h*(.15f + .5f*rnd()); b->br = .78f + .22f*rnd(); t = rnd();
    if (e < .85f && sinf_(x*2.1f + 1.4f*sinf_(y*1.3f)) + sinf_(y*2.7f + 1.2f*sinf_(x*1.7f)) > .95f) { b->h *= .55f; b->ln = b->h*(.9f + .7f*t); }      /* примято ногами */ else if (t < .06f) b->ln = b->h*(.8f + 6*t);      /* редкий поваленный стебель */
    b->dry = rnd() < .30f - .22f*e; b->root = root + (.52f - root)*(1 - e)*(root < .52f); b->mid = mid + (.87f - mid)*(1 - e)*(mid < .87f); }      /* у края основания видны на песке целиком, чёрными быть не должны */
static DWORD dryC(DWORD c, float k) { float q[3] = { 1 - .40f*k, 1 - .04f*k, 1 + .22f*k }; DWORD r = c & 0xFF000000; for (int i = 0; i < 3; i++) { int v = (int)((c >> 8*i & 255)*q[i]); r |= (DWORD)(v > 255 ? 255 : v) << 8*i; } return r; }      /* сухой кончик: синего меньше, красного больше (D3DCOLOR) */
