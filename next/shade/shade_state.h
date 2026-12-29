/* Corner shadows with their own shape for every ledge, and short sun shadows. ACB_SHADE=0 creates the original
   programs and constants. ACB_CONTACT=0 leaves the corners and drops only the sun part (its reads stay). */
/* Two knobs to turn after a look in the game. */
#define SH_CORNER 3.f   /* corners by day, both rings: 1 is build 11 */
#define SH_SUN .8f      /* share of light a short sun shadow takes away, 0 to 1 */
#define SH_S 4.f      /* small ring: frames, cornices, planks */
#define SH_L 4.5f     /* large ring: balconies, arches, foot of walls */
#define SH_NS .95f     /* the same two after dark, matched to the old mean so nights stay as visible */
#define SH_NL 1.2f
#define SH_UP .6f     /* how much more an occluder above shades than the ground below */
static int shOn(void) {
    static int on = -1;
    if (on < 0) { char v[4]; DWORD n = GetEnvironmentVariableA("ACB_SHADE", v, sizeof v); on = !(n == 1 && v[0] == '0'); Log("SHADE on=%d corner=%d sun=%d reach_cm=220 height_cm=35", on, (int)(SH_CORNER*100), (int)(SH_SUN*100)); }
    return on;
}
static float shContact(void) {
    static int on = -1;
    if (on < 0) { char v[4]; DWORD n = GetEnvironmentVariableA("ACB_CONTACT", v, sizeof v); on = !(n == 1 && v[0] == '0'); Log("CONTACT on=%d", on); }
    return on ? SH_SUN : 0;
}
static float shDay(int frame, int sunFrame, float day) {   /* once per frame: 0 night or no sun drawn, 1 day, eased over about two seconds */
    static float s; static int fr = -1; float t = frame - sunFrame < 60 ? day : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
    if (fr != frame) { fr = frame; s += (t - s)*.02f; } return s;
}
static float shWater; static int shWaterF = -99;   /* level of the water drawn last and its frame, set in wet.h */
static void shConst(float k[5][4], float u[3][4], float day, const float *w, const float *sun, float h, float above) {   /* k: c0..c4 of ao(), u: c5 to c7, w: world to view rows or 0, sun: towards it in the world, above: the eye over the water, 1e6 without water */
    k[2][0] = .3f; k[2][1] = 1.8f; k[2][3] = .18f*h; k[3][0] = SH_NS + (SH_S*SH_CORNER - SH_NS)*day; k[3][1] = SH_NL + (SH_L*SH_CORNER - SH_NL)*day;
    for (int i = 0; i < 12; i++) u[i/4][i%4] = 0;
    u[2][3] = 1e6f;
    u[0][2] = .82f + .12f*day; u[0][3] = .45f - .1f*day;
    for (int i = 0; w && i < 3; i++) {
        float l = w[4*i]*w[4*i] + w[4*i+1]*w[4*i+1] + w[4*i+2]*w[4*i+2]; if (!(l > 1e-9f)) return; l = 1/sq(l);
        if (i < 2) u[0][i] = (i ? -SH_UP : SH_UP)*w[4*i+2]*l;      /* screen y runs down */
        u[2][i] = w[4*i+2]*l; u[1][i] = (w[4*i]*sun[0] + w[4*i+1]*sun[1] + w[4*i+2]*sun[2])*l;
    }
    if (w) u[2][3] = above;
    float t = sun[0]*sun[0] + sun[1]*sun[1] + sun[2]*sun[2]; if (w && t > .9f && t < 1.1f) u[1][3] = shContact()*day;
}
