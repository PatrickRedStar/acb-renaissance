/* skeptic check of stone-plaster-2: real swGuess from build13, structured keys */
#include <stdio.h>
#include <stdlib.h>
#include "../../../build13/module/gfx/stone_budget.h"
static SwView view;
static unsigned rnd(unsigned *s){ *s=*s*1664525u+1013904223u; return *s>>8; }
int main(void){
    enum { M=3000 };
    static SwPlace p[M]; static unsigned buf[M]; unsigned s=12345;
    for(int i=0;i<M;i++){
        p[i].key=swMat[rnd(&s)%SW_KINDS].key;
        p[i].nv=24+rnd(&s)%2000; p[i].faces=2+rnd(&s)%766;
        p[i].first=(rnd(&s)%64)*p[i].nv; p[i].start=3*(rnd(&s)%20000);
        buf[i]=0x10000000u+(rnd(&s)%400)*0x1c40u+(rnd(&s)%8)*32u;   /* aligned heap objects + stream offset */
    }
    /* 1. ping-pong between two colliding meshes */
    int a=-1,b=-1;
    for(int i=0;i<M && a<0;i++) for(int j=i+1;j<M;j++){
        SwGuess *g=swGuess(&view,p+i,buf[i]); unsigned ti=g->tag; SwGuess *h=swGuess(&view,p+j,buf[j]);
        if(g==h && h->tag!=ti){ a=i; b=j; break; }
    }
    if(a>=0){
        SwGuess *g=swGuess(&view,p+a,buf[a]); g->lo[0]=0; g->hi[0]=5;          /* A learned */
        int flips=0;
        for(int f=0;f<10;f++){
            SwGuess *x=swGuess(&view,p+b,buf[b]); if(x->hi[0]<x->lo[0]){ flips++; x->lo[0]=0; x->hi[0]=3; }
            SwGuess *y=swGuess(&view,p+a,buf[a]); if(y->hi[0]<y->lo[0]){ flips++; y->lo[0]=0; y->hi[0]=5; }
        }
        printf("pair %d,%d share a slot: first-sight taken %d times in 10 frames (20 = both, every frame)\n",a,b,flips);
    }
    /* 2. how often does a view of N distinct meshes hold a colliding pair */
    for(int N=20;N<=160;N*=2){
        int views=20000,bad=0; long inpair=0;
        for(int v=0;v<views;v++){
            static unsigned short slot[4096]; int hit=0; unsigned tags[160],idx[160];
            for(int k=0;k<N;k++){
                int i=rnd(&s)%M; unsigned h=2166136261u,q[6]={p[i].key,p[i].first,p[i].start,p[i].nv,p[i].faces,buf[i]};
                for(int e=0;e<6;e++) h=(h^q[e])*16777619u; h^=h>>15; if(!h) h=1; tags[k]=h; idx[k]=h&4095;
            }
            for(int k=0;k<N;k++) for(int l=0;l<k;l++) if(idx[k]==idx[l] && tags[k]!=tags[l]){ hit=1; inpair+=2; }
            bad+=hit; (void)slot;
        }
        printf("N=%3d visible meshes: %.1f%% of views hold a colliding pair, %.3f colliding meshes per view (ideal %.3f)\n",
               N,100.0*bad/views,(double)inpair/views,N*(N-1)/4096.0);
    }
    return 0;
}
