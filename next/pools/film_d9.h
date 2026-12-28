/* Select a second program for the known shallow pool only. Original
   water, warm-up draws and missing programs keep the baseline program. */
#ifndef FILM_D9_H
#define FILM_D9_H
#include "film_code.h"

static struct {
    IDirect3DPixelShader9 *shader[4];
    unsigned failed;
    int mode,logged;
} film;

static void filmRelease(void) {
    for(unsigned i=1;i<4;i++) DROP(film.shader[i]);
    memset(&film,0,sizeof film);
}

static int filmInput(DWORD *dst,unsigned words,unsigned pos) {
    if(words<4 || dst[0]!=0xffff0300u || pos<1 || pos>3) return 0;
    unsigned count=0;
    for(unsigned i=1;i<words;) {
        DWORD t=dst[i], op=t&65535u;
        if(op==65535u) return t==65535u && i+1==words && count==1;
        unsigned n=op==65534u?(t>>16)&32767u:(t>>24)&15u;
        if(n>=words-i) return 0;
        if(op==31u && n==2 && dst[i+1]==0x80010005u){
            dst[i+1]=0x80000005u|(pos<<16);
            ++count;
        }
        i+=1+n;
    }
    return 0;
}

static IDirect3DPixelShader9 *filmSelect(Dev *d,IDirect3DPixelShader9 *normal,
                                       int matched,int pos) {
    if(!matched || !normal || pos<1 || pos>3 || (film.failed&(1u<<pos)))return normal;
    if(!film.mode) {
        char value[8]={0};
        DWORD n=GetEnvironmentVariableA("ACB_FILM",value,sizeof value);
        film.mode=(!n || (n==1 && value[0]=='1')) ? 1 : -1;
    }
    if(film.mode<0)return normal;
    if(!film.shader[pos]) {
        /* Like wetScan this is called only from the active render thread. */
        static DWORD words[sizeof FilmP/sizeof *FilmP];
        memcpy(words,FilmP,sizeof FilmP);
        IDirect3DPixelShader9 *created=NULL;
        if(!filmInput(words,sizeof FilmP/sizeof *FilmP,(unsigned)pos)
           || FAILED(IDirect3DDevice9_CreatePixelShader(d,words,&created)) || !created) {
            DROP(created);
            film.failed|=1u<<pos;
            Log("FILM failed=1 frame=%d input=%d",frameNo,pos);
            return normal;
        }
        film.shader[pos]=created;
    }
    return ripe(film.shader[pos]) ? film.shader[pos] : normal;
}

static void filmNote(int active,int pos,UINT faces,HRESULT state,HRESULT draw) {
    if(film.logged || !active || !faces || FAILED(state) || FAILED(draw))return;
    Log("FILM draw=1 frame=%d input=%d faces=%u",frameNo,pos,faces);
    film.logged=1;
}
#endif
