/* Daylight grade strength for the final colour pass, glare and the middle detail band.
   0 leaves all of them exactly as before: ACB_GRADE=0, night, no sky seen yet, or no sun
   shadow map in the last frames (rooms have none, streets always do). */
#ifndef GD_K
#define GD_K .65f     /* share of the way to the reference picture */
#endif
/* Knobs to turn after a look in the game, 0 is none: how far sun and shade part, how firmly glaring sunlit surfaces are held down. */
#define GD_SPLIT 1.f
#define GD_SUN 1.f
#define GD_ROOF .75f     /* share of the shade lift kept in tunnels, neutral in colour */
#define GD_FLASH 1.f     /* most the game's hit blur may multiply the frame by; it asks for more, 1 only blurs */
#define GD_BAND .1f      /* middle detail band */
#define GD_NIGHT .32f    /* how much of the moonlight goes: the frame was brighter at night than by day and lamps lit nothing */
static int skF[2], smF; static float skTod[2]; static float skS(float a, float b, float x);
static float gdDay(int seen, int shade, float tod) {
    if (seen < 0 || shade > 30 || !(tod >= 0 && tod <= 1)) return 0;
    float hr = tod*24; return skS(5.4f, 6.4f, hr)*(1 - skS(19.5f, 20.75f, hr));
}
static float gdDark(int seen, int shade, float tod) {   /* the hours gdDay leaves, under the same open sky */
    if (seen < 0 || shade > 30 || !(tod >= 0 && tod <= 1)) return 0;
    return 1 - gdDay(seen, shade, tod);
}
static int gdOn(void) {
    static int on = -1;
    if (on < 0) { char v[4]; DWORD n = GetEnvironmentVariableA("ACB_GRADE", v, sizeof v); on = !(n == 1 && v[0] == '0'); Log("GRADE on=%d split=%d sun=%d roof=%d flash=%d", on, (int)(GD_SPLIT*100), (int)(GD_SUN*100), (int)(GD_ROOF*100), (int)(GD_FLASH*100)); }
    return on;
}
static int gdFlash(const float *o, float *c) {   /* o, c: constant 3 of a80dd309, x y slope and start, z w bounds of the factor. 0: leave the draw alone */
    static int told; if (!gdOn() || !(o[3] > GD_FLASH)) return 0;
    c[0] = o[0]; c[1] = o[1]; c[2] = o[2]; c[3] = GD_FLASH;
    if (!told) { told = 1; Log("GRADE flash permille=%d held", (int)(o[3]*1000)); } return 1;
}
static float gdForce(void) {   /* once per frame, eased so a new hour or a doorway never pops */
    static int fr = -1, told; static float s;
    if (!gdOn()) return 0;
    if (fr != frameNo) {
        fr = frameNo; s += (GD_K*gdDay(skF[0], frameNo - smF, skTod[0]) - s)*.012f; if (s < .001f) s = 0;
        if (!told && s > .5f*GD_K) { told = 1; Log("GRADE draw=1 frame=%d hour=%d permille=%d", frameNo, (int)(skTod[0]*24), (int)(s*1000)); }
    }
    return s;
}
static float gdNight(void) {   /* once per frame, eased like gdForce */
    static int fr = -1, told; static float s;
    if (!gdOn()) return 0;
    if (fr != frameNo) {
        fr = frameNo; s += (GD_NIGHT*gdDark(skF[0], frameNo - smF, skTod[0]) - s)*.012f; if (s < .001f) s = 0;
        if (!told && s > .5f*GD_NIGHT) { told = 1; Log("GRADE night=1 frame=%d hour=%d permille=%d", frameNo, (int)(skTod[0]*24), (int)(s*1000)); }
    }
    return s;
}
