/* Corner shadows with their own shape for every ledge. ACB_SHADE=0 creates the original programs and constants. */
#define SH_S 4.f      /* small ring: frames, cornices, planks */
#define SH_L 4.5f     /* large ring: balconies, arches, foot of walls */
#define SH_NS .95f    /* the same two after dark, matched to the old mean so nights stay as visible */
#define SH_NL 1.2f
#define SH_UP .6f     /* how much more an occluder above shades than the ground below */
static int shOn(void) {
    static int on = -1;
    if (on < 0) { char v[4]; DWORD n = GetEnvironmentVariableA("ACB_SHADE", v, sizeof v); on = !(n == 1 && v[0] == '0'); Log("SHADE on=%d", on); }
    return on;
}
static float shDay(int frame, int sunFrame, float day) {   /* once per frame: 0 night or no sun drawn, 1 day, eased over about two seconds */
    static float s; static int fr = -1; float t = frame - sunFrame < 60 ? day : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
    if (fr != frame) { fr = frame; s += (t - s)*.02f; } return s;
}
static void shConst(float k[5][4], float u[4], float day, const float *w, float h) {   /* k: c0..c4 of ao(), u: c5, w: world to view rows or 0 */
    k[2][0] = .3f; k[2][1] = 1.8f; k[2][3] = .18f*h; k[3][0] = SH_NS + (SH_S - SH_NS)*day; k[3][1] = SH_NL + (SH_L - SH_NL)*day; u[2] = u[3] = 0;
    for (int i = 0; i < 2; i++) { float l = w ? w[4*i]*w[4*i] + w[4*i+1]*w[4*i+1] + w[4*i+2]*w[4*i+2] : 0; u[i] = l > 1e-9f ? (i ? -SH_UP : SH_UP)*w[4*i+2]/sq(l) : 0; }      /* screen y runs down */
}
