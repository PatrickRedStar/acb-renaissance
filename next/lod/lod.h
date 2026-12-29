/* The game swaps coarse models for detailed ones, and brings small things into view, too near the player.
   ACB_LOD = per cent of the game's own distance multiplier: 100 leaves the game alone, 50 (default) doubles every
   distance below, 20 is the least.

   1. Code, once. Each view the game takes K = 1/tan(22.5 deg) times tan(fov/2) as the scale of every distance that
      picks a level of detail: the mesh, the shader detail and the blend between two levels. A zoomed camera makes
      it smaller, so the game runs with other values of it all the time. The one instruction that reads K gets the
      address of a smaller K of ours instead: four bytes, written at once, and only after all fourteen bytes around
      them are the ones of this build of the game. K itself has other readers and stays.
   2. Data, when the game's values are in place. Things of two classes are not drawn beyond a first and a second
      distance (35..70 and 55..90 m by the Environment setting). The game keeps both as floats made from the two
      whole numbers of its settings; they are divided by the same per cent while they still equal those numbers.
      The game writes them again when the options are applied, so this is looked at every 64 frames.

   Ours K lives on the process heap: an older copy of this module may be gone while the game still reads it. */
#define LOD_SITE 0x684422u      /* mov ecx,edi; fmul qword [K]; fstp dword [esi+2B0h] */
#define LOD_K 0x1F85878u
#define LOD_CFG 0x25A9FA8u      /* settings: int +34h first distance, +38h second */
#define LOD_ENGINE 0x25A0284u   /* pointer; float +B0h first distance, +B8h second */
#define LOD_IMAGE 0x25AA000u
typedef DWORD __attribute__((aligned(1))) LodWord; typedef BYTE *__attribute__((aligned(1))) LodPtr;
static struct { int pct, code, said; BYTE *exe; double *k; } ld;
static int lodPercent(void) {
    char e[8]; DWORD n = GetEnvironmentVariableA("ACB_LOD", e, sizeof e); int v = 0; if (!n || n >= sizeof e) return 50;
    for (DWORD i = 0; i < n; i++) { if (e[i] < '0' || e[i] > '9') return 50; v = v*10 + e[i] - '0'; }
    return v < 20 ? 20 : v > 100 ? 100 : v; }
/* 1 = the instruction now reads *k. Nothing is written unless every byte is the expected one. */
static int lodCode(BYTE *exe, int pct, double *k) {
    static const BYTE P[14] = { 0x8B, 0xCF, 0xDC, 0x0D, 0, 0, 0, 0, 0xD9, 0x9E, 0xB0, 0x02, 0x00, 0x00 };
    BYTE *s = exe + LOD_SITE; LodWord *q = (LodWord *)(s + 4); DWORD was = *q, o; double old = *(double *)(exe + LOD_K);
    for (int i = 0; i < 14; i++) if ((i < 4 || i > 7) && s[i] != P[i]) { Log("LOD off: other code at %x, byte %d is %x", s, i, s[i]); return 0; }
    if (was != (DWORD)(size_t)(exe + LOD_K) || !(old > 2.4142 && old < 2.4143)) { Log("LOD off: other operand %x at %x, K*1000=%d", was, s, (int)(old*1000)); return 0; }
    if (!VirtualProtect(q, 4, PAGE_EXECUTE_READWRITE, &o)) { Log("LOD off: no write at %x", s); return 0; }
    *k = old*pct/100; *q = (DWORD)(size_t)k; VirtualProtect(q, 4, o, &o);
    Log("LOD pct=%d at=%x operand %x -> %x K*1000 %d -> %d", pct, s, was, *q, (int)(old*1000), (int)(*k*1000)); return 1; }
/* g = the engine's first distance, g[2] its second; c = the settings. 1 written, 0 already ours, -1 not the game's values. */
static int lodFar(float *g, const int *c, int pct) {
    int a = c[13], b = c[14]; if (a < 10 || b < a || b > 500) return -1; float na = a*100.f/pct, nb = b*100.f/pct;
    if (g[0] == na && g[2] == nb) return 0; if (g[0] != (float)a || g[2] != (float)b) return -1;
    g[2] = nb; g[0] = na; return 1; }
static void lodApply(BYTE *exe) {
    ld.pct = lodPercent(); if (ld.pct == 100) { Log("LOD pct=100: nothing patched"); return; }
    ld.k = HeapAlloc(GetProcessHeap(), 0, sizeof(double)); if (!ld.k) { Log("LOD off: no memory"); return; }
    ld.code = lodCode(exe, ld.pct, ld.k); if (ld.code) ld.exe = exe; }
static void lodInit(void) {
    static int once; if (once) return; once = 1; BYTE *b = (BYTE *)GetModuleHandleA(0);
    IMAGE_NT_HEADERS *h = b && *(WORD *)b == 0x5A4D ? (IMAGE_NT_HEADERS *)(b + *(DWORD *)(b + 0x3C)) : 0;
    if (!h || h->Signature != 0x4550 || h->OptionalHeader.SizeOfImage < LOD_IMAGE) { Log("LOD off: other program"); return; }
    lodApply(b); }
static void lodPulse(void) {
    if (!ld.code || frameNo & 63) return; BYTE *e = *(LodPtr *)(ld.exe + LOD_ENGINE); MEMORY_BASIC_INFORMATION m; const int *c = (const int *)(ld.exe + LOD_CFG);
    if (!e || !VirtualQuery(e + 0xB0, &m, sizeof m) || m.State != MEM_COMMIT || m.Protect != PAGE_READWRITE) return;
    float *g = (float *)(e + 0xB0); int r = lodFar(g, c, ld.pct);
    if (r > 0) { ld.said = 0; Log("LOD far frame=%d first %d -> %d m, second %d -> %d m", frameNo, c[13], (int)g[0], c[14], (int)g[2]); }
    else if (r < 0 && !ld.said) { ld.said = 1; Log("LOD far off: settings %d %d, engine %d %d", c[13], c[14], (int)g[0], (int)g[2]); } }
