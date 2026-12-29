/* A small ps_3_0 extension generated for one verified y6 WIDE program.
   No shader dump is built in. Keep both colour alphas and the second
   material's UVs, normal and colour untouched. */
#ifndef ROME_PAVING_SHADER
#define ROME_PAVING_SHADER
#ifdef _WIN32
typedef DWORD RpWord;
#else
typedef unsigned RpWord;
#endif
typedef char RpWordSize[(sizeof(RpWord)==4 && sizeof(float)==4)?1:-1];
enum { RP_IN=1548,RP_MAX=1728 };
static int rpFamily(const RpWord *k) {
    if(k[0]!=0x672b6a85u || k[2]!=0x55b92664u) return 0;
    if(k[1]==0xec862f5eu && k[3]==0x329d5179u) return 1;
    if(k[1]==0xa4ab8819u && k[3]==0x25beef0du) return 2;
    if(k[1]==0x58cfcca4u && k[3]==0xa81d52d0u) return 3;
    return 0;
}
static unsigned rpHash(const RpWord *words,unsigned count) {
    const unsigned char *p=(const unsigned char*)words;
    unsigned h=2166136261u;
    for(unsigned i=0;i<count*4;i++) h=(h^p[i])*16777619u;
    return h;
}
/* WIDE computes the world-space eye vector in r13.xyz before
   sampling s0. Registers r16..20, c210..211 and s7 are free on this
   exact variant. Reuse its signed tangent frame v5, -v6, v7. */
static unsigned rpInsert(RpWord *o,unsigned phase) {
    unsigned m=0;
    const RpWord color=0x70000u,all=0xf0000u,xy=0x30000u;
    const RpWord x=0x10000u,y=0x20000u,z=0x40000u,w=0x80000u;
    const RpWord v=0x10000000u,c=0x20000000u,s=0x20000800u;
    const RpWord minus=0x01000000u,absmod=0x0b000000u,sat=0x00100000u;
#define RP_W(q) o[m++]=(RpWord)(q)
#define RP_D(r,mask) RP_W(0x80000000u|(r)|(mask))
#define RP_S(r,sw) RP_W(0x80000000u|(r)|((RpWord)(sw)<<16))
#define RP_TEX(reg,num) do { RP_W(0x0500005d);RP_D(reg,all);RP_S(16,0xe4);RP_S(s|(num),0xe4);RP_S(19,0xe4);RP_S(20,0xe4); } while(0)
    if(phase==0) {
        RP_W(0x0200001f); RP_W(0x90000000); RP_D(s|7,all);
        const float k[2][4]={{-.1f,1.35f,.60f,.025f},{.012f,-.0072f,.27f,.849f}};
        for(int i=0;i<2;i++){
            RP_W(0x05000051); RP_D(c|(210+i),all);
            memcpy(o+m,k[i],16); m+=4;
        }
    } else if(phase==1) {
        /* After native s0. Near factor is 1 through 3.5 m, 0 at 13.5 m. */
        /* WIDE has already overwritten r13.w with its own far fade. */
        RP_W(0x03000008); RP_D(17,w); RP_S(13,0xe4); RP_S(13,0xe4);
        RP_W(0x0300000b); RP_D(17,w); RP_S(17,0xff); RP_S(c|210,0xff);
        RP_W(0x02000007); RP_D(17,w); RP_S(17,0xff);
        RP_W(0x02000006); RP_D(17,w); RP_S(17,0xff);
        RP_W(0x04000004); RP_D(16,w|sat); RP_S(17,0xff); RP_S(c|210,0); RP_S(c|210,0x55);
        for(unsigned j=0;j<3;j++){
            RP_W(0x03000008); RP_D(17,x<<j); RP_S(13,0xe4); RP_S(v|(5+j)|(j==1?minus:0),0xe4);
        }
        RP_W(0x04000004); RP_D(17,w); RP_S(17,0xff); RP_S(c|210,0xaa); RP_S(c|210,0xff);
        RP_W(0x0300000b); RP_D(17,z); RP_S(17|absmod,0xaa); RP_S(17,0xff);
        RP_W(0x02000006); RP_D(17,z); RP_S(17,0xaa);
        RP_W(0x03000005); RP_D(17,xy); RP_S(17,0xe4); RP_S(17,0xaa);
        /* Stable mip selection from unwarped UVs, including at a seam. */
        RP_W(0x0200005b); RP_D(19,all); RP_S(v,0x44);
        RP_W(0x0200005c); RP_D(20,all); RP_S(v,0x44);
        RP_W(0x03000042); RP_D(18,all); RP_S(v,0xe4); RP_S(s|7,0xe4);
        RP_W(0x04000004); RP_D(18,y); RP_S(18,0); RP_S(c|211,0); RP_S(c|211,0x55);
        RP_W(0x03000005); RP_D(18,y); RP_S(18,0x55); RP_S(16,0xff);
        RP_W(0x04000004); RP_D(16,xy); RP_S(17,0xe4); RP_S(18,0x55); RP_S(v,0xe4);
        RP_TEX(18,7);
        /* Contact response at shifted height. Mean ~1 on this field. */
        RP_W(0x04000004); RP_D(16,z); RP_S(18,0); RP_S(c|211,0xaa); RP_S(c|211,0xff);
        RP_TEX(18,0);
        /* The normal decoder multiplies R by A. Shift both channels. */
        RP_W(0x04000012); RP_D(1,all); RP_S(16,0xff); RP_S(18,0xe4); RP_S(1,0xe4);
    } else {
        /* After native s2. Preserve r4.w used by the grass/dirt blend. */
        RP_TEX(18,2);
        RP_W(0x03000005); RP_D(18,color); RP_S(18,0xe4); RP_S(16,0xaa);
        RP_W(0x04000012); RP_D(4,color); RP_S(16,0xff); RP_S(18,0xe4); RP_S(4,0xe4);
    }
#undef RP_TEX
#undef RP_S
#undef RP_D
#undef RP_W
    return m;
}
static unsigned rpPatch(const RpWord *a,unsigned n,RpWord *out,unsigned capacity) {
    if(n!=RP_IN || capacity<RP_MAX || a[0]!=0xffff0300u || a[n-1]!=0xffffu ||
       a[632]!=0x03000042u || a[763]!=0x03000042u || rpHash(a,n)!=0x11120388u) return 0;
    const unsigned split[3]={556,636,767};
    unsigned m=0,from=0;
    for(unsigned p=0;p<3;p++){
        unsigned span=split[p]-from;
        memcpy(out+m,a+from,span*4); m+=span;
        RpWord ins[128];
        unsigned count=rpInsert(ins,p);
        if(m+count+n-split[p]>capacity) return 0;
        memcpy(out+m,ins,count*4); m+=count; from=split[p];
    }
    memcpy(out+m,a+from,(n-from)*4);
    return m+n-from;
}
#endif
