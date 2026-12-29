/* A private displacement field for a single verified Trim 02A atlas.
   Units here are 1/256 of the atlas. swTrim, shared edge anchors and the
   existing 21 mm distance envelope still apply to all generated vertices. */
#ifndef STONE_MOULDING_H
#define STONE_MOULDING_H
#define SW_MOULD_KEY 0x9f798707u

static inline int swMouldClamp(int x,int a,int b) {
    return x<a?a:x>b?b:x;
}
static inline int swMouldNear(int x,int y) { return x<y?x:y; }

/* An integer ease over the last four samples of a stone face. Keep the
   mortar and one full sample on each side so the interpolator has support. */
static inline int swMouldRamp(int d) {
    d=swMouldClamp(d,0,4);
    return d*d*(6-d); /* 0, 5, 16, 27, 32 */
}
static inline int swMouldMix(int h,int target,int weight) {
    int t=swMouldClamp(target,0,255);
    return (h*(32-weight)+t*weight+16)>>5;
}

/* Model two fillets and a rounded bead above the carved strip. The
   narrow shadow groove between the mouldings stays at mortar height.
   A second, wider bevel follows the lower sill. */
static inline int swMouldBand(int x,int y,int h) {
    static const SwU8 upper[]={152,162,178,190,183,165,176,166,146,181,203,188,155};
    static const SwU8 lower[]={151,155,161,169,179,187,190,183,171,157,144,135,145,166,178,162};
    int target,edge,center;
    if(y>=97 && y<=109) {
        target=upper[y-97];
        edge=swMouldNear(x-42,222-x);
        center=154;
    } else if(y>=225 && y<=240) {
        target=lower[y-225];
        edge=swMouldNear(x-5,248-x);
        center=141;
    } else return h;
    if(edge<=0 || h<82 || h>220)return h;
    /* Preserve tooling and weathering at reduced amplitude. The atlas
       ends of the upper band contain mitres, not the straight section. */
    int worn=swMouldClamp((h-center)/4,-9,9);
    return swMouldMix(h,target+worn,swMouldRamp((edge+1)/2));
}
static inline int swMouldStone(int x,int y,int h) {
    static const SwU8 end[]={0,54,109,161,196,232,255};
    static const SwU8 bed[]={161,164,162,165,161,163};
    if(y<=130 || y>=190 || x<=1 || x>=254 || h<127 || h>173)return h;
    int i=0;
    while(x>end[i+1])i++;
    int left=x-end[i],right=end[i+1]-x;
    int du=swMouldNear(left,right)-1,dv=swMouldNear(y-130,190-y);
    int edge=swMouldNear(du,dv);
    if(edge<=0)return h;
    /* Each face has a shallow individual rake. Borders taper into the
       original joint. No offset is applied to an adjacent atlas island. */
    int rake=((i&1)?left-right:right-left)*2/(left+right);
    int hand=swMouldClamp((h-148)/3,-3,3);
    return swMouldMix(h,bed[i]+rake+hand,swMouldRamp(edge));
}
static inline int swMouldPrepare(unsigned key,SwU8 *map) {
    if(key!=SW_MOULD_KEY || !map || SW_SIDE!=256)return 0;
    /* Identify the entire decoded L8 chart before touching a single byte.
       A different map with the same material key uses original relief. */
    unsigned id=2166136261u;
    for(int i=0;i<SW_SIDE*SW_SIDE;i++)id=(id^map[i])*16777619u;
    if(id!=0x09380407u)return 0;
    for(int y=97;y<=240;y++) {
        if((y>109 && y<=130) || (y>=190 && y<225))continue;
        SwU8 *row=map+SW_SIDE*y;
        for(int x=2;x<254;x++)
            row[x]=(SwU8)(y>130&&y<190?swMouldStone(x,y,row[x]):swMouldBand(x,y,row[x]));
    }
    return 1;
}
#endif
