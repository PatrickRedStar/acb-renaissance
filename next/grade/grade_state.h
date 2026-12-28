/* Daylight grade strength for the final colour pass and corner shadows.
   0 leaves both exactly as before: ACB_GRADE=0, night, or no sky seen yet. */
#ifndef GD_K
#define GD_K .65f     /* share of the way to the reference picture */
#endif
#ifndef GD_AO
#define GD_AO .25f    /* extra corner shadow at full strength */
#endif
static int skF[2]; static float skTod[2]; static float skS(float a, float b, float x);
static float gdDay(int seen, float tod) {
    if (seen < 0 || !(tod >= 0 && tod <= 1)) return 0;
    float hr = tod*24; return skS(5.4f, 6.4f, hr)*(1 - skS(19.5f, 20.75f, hr));
}
static float gdForce(void) {   /* once per frame, eased so a new hour never pops */
    static int on = -1, fr = -1, told; static float s;
    if (on < 0) { char v[4]; DWORD n = GetEnvironmentVariableA("ACB_GRADE", v, sizeof v); on = !(n == 1 && v[0] == '0'); Log("GRADE on=%d", on); }
    if (!on) return 0;
    if (fr != frameNo) {
        fr = frameNo; s += (GD_K*gdDay(skF[0], skTod[0]) - s)*.03f; if (s < .001f) s = 0;
        if (!told && s > .5f*GD_K) { told = 1; Log("GRADE draw=1 frame=%d hour=%d permille=%d", frameNo, (int)(skTod[0]*24), (int)(s*1000)); }
    }
    return s;
}
