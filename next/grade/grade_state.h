/* Daylight grade strength for the final colour pass, bounce light and the middle detail band.
   0 leaves all of them exactly as before: ACB_GRADE=0, night, no sky seen yet, or no sun
   shadow map in the last frames (rooms have none, streets always do). */
#ifndef GD_K
#define GD_K .65f     /* share of the way to the reference picture */
#endif
/* Added to the pass constants at full strength. */
#define GD_GI (GIK*.6f)  /* bounce light */
#define GD_LIM 1.5f      /* its ceiling */
#define GD_BAND .3f      /* middle detail band: gives edges back what the shade lift takes */
static int skF[2], smF; static float skTod[2]; static float skS(float a, float b, float x);
static float gdDay(int seen, int shade, float tod) {
    if (seen < 0 || shade > 30 || !(tod >= 0 && tod <= 1)) return 0;
    float hr = tod*24; return skS(5.4f, 6.4f, hr)*(1 - skS(19.5f, 20.75f, hr));
}
static float gdForce(void) {   /* once per frame, eased so a new hour or a doorway never pops */
    static int on = -1, fr = -1, told; static float s;
    if (on < 0) { char v[4]; DWORD n = GetEnvironmentVariableA("ACB_GRADE", v, sizeof v); on = !(n == 1 && v[0] == '0'); Log("GRADE on=%d", on); }
    if (!on) return 0;
    if (fr != frameNo) {
        fr = frameNo; s += (GD_K*gdDay(skF[0], frameNo - smF, skTod[0]) - s)*.012f; if (s < .001f) s = 0;
        if (!told && s > .5f*GD_K) { told = 1; Log("GRADE draw=1 frame=%d hour=%d permille=%d", frameNo, (int)(skTod[0]*24), (int)(s*1000)); }
    }
    return s;
}
