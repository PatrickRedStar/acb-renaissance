/* Adapt the four exact local SM3 programs listed in swPrograms. No source
   bytecode is stored here. The result is built when the device needs it. */
#ifndef STONE_VS_H
#define STONE_VS_H
#define SW_PROGRAM_WORDS 576
/* Uncoloured and coloured, first for one layer, then for two. The two-layer
   programs pass both fourth components on as blend weights. */
static const struct { unsigned words,hash; } swPrograms[4]={
    {417,0x3ca97557u},{420,0x4d76bef0u},{455,0xf46bd9c9u},{458,0xeccbb5a1u}};
#define SW_DEPTH .05f   /* share of the rise left in the depth buffer */
#define SW_GRAZE 8.f    /* longest way back along the view ray, in relief heights */
/* z = A*w - near for every vertex: the near plane, 0 if the rows are not such a projection. */
static inline float swNear(const float *z,const float *w) {
    float l=w[0]*w[0]+w[1]*w[1]+w[2]*w[2],a=(z[0]*w[0]+z[1]*w[1]+z[2]*w[2])/(l>1e-12f?l:1),n=a*w[3]-z[3];
    return l>1e-12f && a>=.9f && a<=1.1f && n>1e-4f && n<2 ? n : 0;
}
static unsigned swVertexProgram(DWORD *dst,unsigned capacity,const DWORD *src,
                                unsigned count,int color,int tilt) {
    int layered=count==455u+3u*color;
    if((unsigned)color>1 || (count!=417u+3u*color && !layered) || (layered && tilt) || src[0]!=0xfffe0300 ||
       src[count-1]!=0x0000ffff) return 0;
    unsigned pos=(layered?191:172)+3*color,decl=(layered?161:145)+3*color,at=pos+33,sun=pos+(layered?158:138);
    unsigned normal=0x90e40000u+(layered ? 2 : 3+color);
    if(src[pos]!=0x03000005 || src[pos+4]!=0x03000005 ||
       src[pos+11]!=normal || src[pos+19]!=normal+1 ||
       src[pos+24]!=0x03000005 || src[pos+28]!=0x04000004 ||
       src[at]!=0x0300000c || src[sun]!=0x03000009 || src[sun+3]!=0xa0e40008) return 0;
    /* r1, r2, r3 hold N, T and N x T. c255.y is the signed slope unit
       multiplied by the same fade as the displacement. At zero weight
       the original basis survives, including non-unit imported normals.
       No other constant registers or additional streams are needed. */
    const DWORD basis[]={
        0x03000002,0x80010004,0x90ff0003u+color,0xa0550004,  /* x = N.w-127 */
        0x03000002,0x80020004,0x90ff0004u+color,0xa0550004,  /* y = T.w-127 */
        0x03000005,0x80030004,0x80e40004,0xa05500ff,        /* xy *= scale */
        0x04000004,0x80070005,0x80e40002,0x80000004,0x80e40001, /* N+xT */
        0x04000004,0x80070005,0x80e40003,0x80550004,0x80e40005, /* +yB */
        0x04000004,0x80070002,0x81000004,0x80e40001,0x80e40002, /* T-xN */
        0x04000004,0x80040004,0x80000004,0x80000004,0xa0ff0004, /* 1+x*x */
        0x04000004,0x80080004,0x80550004,0x80550004,0x80aa0004, /* +y*y */
        0x02000007,0x80040004,0x80aa0004,
        0x02000007,0x80080004,0x80ff0004,
        0x03000005,0x80070002,0x80e40002,0x80aa0004,
        0x03000005,0x80070001,0x80e40005,0x80ff0004,
        0x03000005,0x80070003,0x80d20001,0x80c90002,           /* B' = N' x T' */
        0x04000004,0x80070003,0x80c90001,0x80d20002,0x81e40003
    };
    /* The game hangs panels, glass and frames a few millimetres in front of a wall, the relief rises centimetres.
       Each vertex keeps its place on the screen but takes the depth at which its view ray meets the flat wall:
       1/w changes by the factor d.n/e.n. The normal, not the rise, gives the plane, a lip also reaches along the wall.
       c255.z is the near plane times the share taken back, the rest keeps the order of the relief itself. c255.w
       bounds the way along the ray at grazing angles. The constants of the unpacking are in c4 or c5. */
    const DWORD depth[]={
        0x03000002,0x80070005,0x80e40000,0x91e40000,         /* r5 = d = rise */
        0x03000002,0x80070006,0xa0e4000c,0x91e40000,         /* r6 = e = eye - flat vertex */
        0x03000002,0x80070007,src[pos+10],normal,            /* r7 = n, any length */
        0x03000008,0x80080005,0x80e40005,0x80e40007,
        0x03000008,0x80080006,0x80e40006,0x80e40007,
        0x0300000b,0x80080006,0x8bff0006,src[pos+2],
        0x02000006,0x80080006,0x80ff0006,
        0x03000005,0x80080005,0x80ff0005,0x80ff0006,         /* d.n/e.n */
        0x03000008,0x80080006,0x80e40006,0x80e40006,
        0x02000007,0x80080006,0x80ff0006,
        0x02000006,0x80080006,0x80ff0006,
        0x03000002,0x80080006,0x80ff0006,0xa0ff00ff,
        0x02000006,0x80080006,0x80ff0006,
        0x03000005,0x80080006,0x80ff0006,0xa0ff00ff,         /* limit/(|e|+limit), always below one */
        0x0300000a,0x80080005,0x80ff0005,0x80ff0006,
        0x04000004,0x80040004,0x80ff0005,0xa0aa00ff,0x80aa0004
    };
    unsigned extra=tilt ? (unsigned)(sizeof(basis)/sizeof(*basis)) : 0,push=sizeof(depth)/sizeof(*depth);
    if(capacity<count+extra+push+3) return 0;
    for(unsigned j=0;j<decl;j++) dst[j]=src[j];
    /* Use the three words saved by the decoded position for TEXCOORD6.
       The input's w still carries the original tangent handedness. */
    dst[decl]=0x0200001f; dst[decl+1]=0x80060005; dst[decl+2]=0x900f0005u+color;
    for(unsigned j=decl;j<pos;j++) dst[j+3]=src[j];
    dst[pos+3]=0x04000004; dst[pos+4]=0x80070000; dst[pos+5]=0x90e40005u+color;
    dst[pos+6]=0xa00000ff; dst[pos+7]=0x90e40000;
    for(unsigned j=pos+8;j<at;j++) dst[j]=src[j];
    for(unsigned j=0;j<extra;j++) dst[at+j]=basis[j];
    for(unsigned j=at;j<sun;j++) dst[extra+j]=src[j];
    for(unsigned j=0;j<push;j++) dst[extra+sun+j]=depth[j];
    extra+=push;
    /* The shadow map holds the flat wall. World position and the sun coordinate stay on it:
       the soft shadow takes the slope of its receiver from there, and each facet shaded itself. */
    dst[extra+sun]=0x02000001; dst[extra+sun+1]=0x80070000; dst[extra+sun+2]=0x90e40000;      /* mov r0.xyz, v0 */
    for(unsigned j=sun;j<count;j++) dst[extra+3+j]=src[j];
    return count+extra+3;
}
#endif
