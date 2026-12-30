/* Model of the read budget in hoDraw (holds_d9.h:253): N known submeshes drawn every frame in a fixed
   order, one new submesh drawn last from frame 1000. mode 0: code as built; 1: reviewer's fix
   (re-check only as first read); 2: re-checks leave one read only in the frame after a submesh waited. */
#include <stdio.h>
enum { HO_READS=2, HO_CHECK=60, MAXN=400 };
typedef struct { int state,checked; } S;
static void run(int N,int mode) {
    S s[MAXN+1]={0}; int owed=-9,learned=-1,last[MAXN+1]={0},worst=0;
    for(int i=0;i<=N;i++) s[i].state=i<N?2:0;
    for(int f=1;f<4000;f++) {
        int reads=0;
        if(f==1000) s[N].state=1;
        for(int i=0;i<=N;i++) { S *c=s+i; if(!c->state) continue;
            int due=!c->checked || f-c->checked>=HO_CHECK;
            int room=mode==1?(c->state==1?HO_READS:1):mode==2?(c->state==1||owed<f-1?HO_READS:1):HO_READS;
            if(c->state<3 && due && reads<room) { reads++; if(c->state==2 && f>2000 && f-last[i]>worst && last[i]) worst=f-last[i]; last[i]=f; c->checked=f; if(c->state==1) { c->state=2; learned=f; } }
            else if(c->state==1 && due) owed=f;
        }
    }
    int never=0; for(int i=0;i<N;i++) never+=last[i]<3000;
    printf("N=%3d mode=%d: new submesh read after %4d frames; known ones without a re-check in the last 1000 frames: %d; longest gap %d\n",N,mode,learned<0?-1:learned-1000,never,worst);
}
int main(void) { static const int n[]={60,100,118,119,120,121,150}; for(int m=0;m<3;m++) for(unsigned i=0;i<sizeof n/sizeof *n;i++) run(n[i],m); return 0; }
