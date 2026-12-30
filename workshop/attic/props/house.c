#define main main_
#include "test_props.c"
#undef main
#include <time.h>
static double now(void){struct timespec a;clock_gettime(CLOCK_MONOTONIC,&a);return a.tv_sec*1e6+a.tv_nsec/1e3;}
/* argv: offset. Writes spots (text) and own meshes (binary) for every house. */
int main(int ac,char**av){ float DX=atof(av[1]); FILE*f=fopen(av[2],"rb"),*t=fopen(av[3],"r"),*o=fopen(av[4],"w"),*mb=fopen(av[5],"wb"); int n,b=0,own=0; static PrFace N[60000]; static int W[2][PR_REASONS],cnt[PR_ALL]; int over=0,maxn=0; double worst[2]={0},total=0,evals=0;
 while(fread(&n,4,1,f)==1){ float lo[3],hi[3]; char name[200]; fread(lo,4,3,f);fread(hi,4,3,f);fscanf(t,"%199s",name); PrFace*A=malloc((n+2)*sizeof*A); fread(A,sizeof*A,n,f); for(int i=0;i<n;i++)for(int k=0;k<3;k++){A[i].p[3*k]+=DX;A[i].p[3*k+1]+=DX*.7f;} lo[0]+=DX;hi[0]+=DX;lo[1]+=DX*.7f;hi[1]+=DX*.7f;
  float G=lo[2]>-.5f?lo[2]:0; nf=0; ground(lo[0]-20,lo[1]-20,hi[0]+20,hi[1]+20,G); A[n]=F[0];A[n+1]=F[1];n+=2; float ceil=G+1.7f+9;
  static struct{PrSpot s;PrSlot z;}K[4000];int k=0;
  for(int i=0;i<n-2;i++){ if(A[i].flag||ab(A[i].n[2])>.1f||prMin3(A[i].p[2],A[i].p[5],A[i].p[8])>ceil)continue; PrSlot s[100];int m=prSlots(A+i,s,100);
   for(int j=0;j<2*m;j++){PrSlot*z=s+j/2;int h=j&1;if(h?prHungKind(z)<0:prSeldom(z))continue; int dup=0;for(int q=0;q<k;q++)dup|=(K[q].s.kind>=PR_KINDS)==h&&K[q].z.h==z->h&&ab(K[q].z.x[0]-z->x[0])+ab(K[q].z.x[1]-z->x[1])<.3f;if(dup)continue;
    int c=0;for(int q=0;q<n;q++){PrFace*g=A+q;int out=prMin3(g->p[2],g->p[5],g->p[8])>ceil;for(int e=0;e<2;e++)out|=prMax3(g->p[e],g->p[3+e],g->p[6+e])<z->x[e]-3.2f||prMin3(g->p[e],g->p[3+e],g->p[6+e])>z->x[e]+3.2f;if(!out)N[c++]=*g;}
    if(c>maxn)maxn=c;if(c>12000){over++;continue;} PrSpot p;PrMesh M={v,ix,nn,0,0,0};double a=now();int r=h?prHang(N,c,z,&p,&M):prStreet(N,c,z,&p);a=now()-a;total+=a;evals++;if(a>worst[h])worst[h]=a;W[h][r]++;if(r)continue;
    int hit=0;for(int q=0;q<k;q++){if((K[q].s.kind>=PR_KINDS)!=h)continue;float x=K[q].s.p[0]-p.p[0],y=K[q].s.p[1]-p.p[1],w=p.kind==PR_LANTERN&&K[q].s.kind==PR_LANTERN?6:(h?prHung[p.kind-PR_KINDS].s+prHung[K[q].s.kind-PR_KINDS].s:prSize[p.kind].r+prSize[K[q].s.kind].r);int lap=!h||(K[q].s.p[2]+prHung[K[q].s.kind-PR_KINDS].up>p.p[2]-prHung[p.kind-PR_KINDS].down&&K[q].s.p[2]-prHung[K[q].s.kind-PR_KINDS].down<p.p[2]+prHung[p.kind-PR_KINDS].up);hit|=x*x+y*y<w*w&&lap;}if(hit)continue;
    K[k].s=p;K[k++].z=*z;cnt[p.kind]++;int id=-1;if(p.kind>=PR_DRAPE){int H[3]={M.nv,M.nt,M.solid};fwrite(H,4,3,mb);fwrite(v,32,M.nv,mb);fwrite(ix,6,M.nt,mb);id=own++;}
    fprintf(o,"%d %s %d %f %f %f %f %f %f %f %f %d\n",b,name,p.kind,p.p[0],p.p[1],p.p[2],p.c,p.s,p.kind<PR_KINDS?p.p[0]-z->n[0]*(prSize[p.kind].r+.03f):z->x[0],p.kind<PR_KINDS?p.p[1]-z->n[1]*(prSize[p.kind].r+.03f):z->x[1],G,id);
    if(!h){PrSpot e;int want=1+(int)(z->h>>11&3),got=0;if(want==4)want=2;for(int u=0;u<PR_MATES&&got<want;u++){if(prMate(N,c,z,&p,u,&e))continue;int hit2=0;for(int q=0;q<k;q++){if(K[q].s.kind>=PR_KINDS)continue;float x=K[q].s.p[0]-e.p[0],y=K[q].s.p[1]-e.p[1],w=prSize[e.kind].r+prSize[K[q].s.kind].r;hit2|=x*x+y*y<w*w;}if(hit2)continue;K[k].s=e;K[k++].z=*z;cnt[e.kind]++;got++;
     fprintf(o,"%d %s %d %f %f %f %f %f %f %f %f %d\n",b,name,e.kind,e.p[0],e.p[1],e.p[2],e.c,e.s,e.p[0]-z->n[0]*(prSize[e.kind].r+.03f),e.p[1]-z->n[1]*(prSize[e.kind].r+.03f),G,-1);}}} } free(A);b++; }
 printf("houses %d near %d over %d worst street %.0f hang %.0f mean %.0f us\nstreet:",b,maxn,over,worst[0],worst[1],total/evals);for(int i=0;i<PR_REASONS;i++)printf(" %d",W[0][i]);printf("\nhang:  ");for(int i=0;i<PR_REASONS;i++)printf(" %d",W[1][i]);printf("\nkinds: ");for(int i=0;i<PR_ALL;i++)printf(" %d",cnt[i]);puts("");}
