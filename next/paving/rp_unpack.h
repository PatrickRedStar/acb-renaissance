/* Whole, zero-based D3D9 road buffers. The caller must match the declaration
   first. Never infer a vertex declaration or a buffer range from stride alone. */
#ifndef RP_UNPACK_H
#define RP_UNPACK_H
#include "rp_road.h"

static unsigned rpRead16(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1]<<8);
}
static long rpShort(const unsigned char *p) {
    unsigned v=rpRead16(p);
    return v>=32768u ? (long)v-65536L : (long)v;
}

static int rpUnpack(SwInput *in,const unsigned char *data,unsigned bytes,unsigned stride,
                    const unsigned char *aux,unsigned auxBytes,const unsigned char *indices,
                    unsigned indexBytes,unsigned nv,unsigned faces) {
    if(!in) return 0;
    in->count=in->faces=0;
    if(!data || !indices || nv<3 || nv>SW_LIMIT || !faces || faces>SW_MAXF) return 0;
    int split=stride==24;
    if((!split && stride!=28) || bytes!=stride*nv || indexBytes!=6u*faces) return 0;
    if(split ? (!aux || auxBytes!=4u*nv) : (aux!=0 || auxBytes!=0)) return 0;
    for(unsigned i=0;i<3u*faces;i++) {
        unsigned index=rpRead16(indices+2*i);
        if(index>=nv) return 0;
        in->ix[i]=(SwU16)index;
    }
    for(unsigned i=0;i<nv;i++) {
        const unsigned char *s=data+stride*i;
        SwVertex *v=in->v+i;
        long w=rpShort(s+6);
        if(!w) return 0;
        /* Match native SHORT4 scale. The signs encode handedness. */
        float scale=(float)(w<0?-w:w)*3.81481368e-6f;
        v->p[3]=w<0?-1.f:1.f;
        for(int j=0;j<3;j++) {
            float x=(float)rpShort(s+2*j)*scale;
            if(!(x>=-1024.f && x<=1024.f)) return 0;
            v->p[j]=x;
            v->delta[j]=0.f;
        }
        for(int j=0;j<2;j++) {
            long t=rpShort(s+16+2*j);
            /* The native fixture has not verified the asymmetric endpoint. */
            if(t==-32768L) return 0;
            v->uv[j]=(float)t/32767.f;
        }
        for(int j=0;j<4;j++) {
            v->normal[j]=s[8+j];
            v->tangent[j]=s[12+j];
            v->color[j]=s[20+(split && (j==0 || j==2) ? 2-j : j)];
        }
        /* TEXCOORD4.x is R in both D3DCOLOR (BGRA) and UBYTE4N (RGBA). */
        v->light=(split ? aux[4*i+2] : s[24])/255.f;
    }
    in->count=nv;
    in->faces=faces;
    return 1;
}
#endif
