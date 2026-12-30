/* props OUT DX: street and wall props of next/props placed on real.bin houses. Build with -I<clone>/next/props. After the props agent's harness. */
#define main main_
#include "test_props.c"
#undef main
int main(int ac,char**av){ float DX=ac>2?atof(av[2]):0; FILE*f=fopen("real.bin","rb"),*o=fopen(av[1],"wb"); int n,b=0; static PrFace N[60000];
 while(fread(&n,4,1,f)==1){ float lo[3],hi[3]; if(fread(lo,4,3,f)!=3||fread(hi,4,3,f)!=3)return 2; PrFace*A=malloc((n+2)*sizeof*A); if(fread(A,sizeof*A,n,f)!=(size_t)n)return 2;
  for(int i=0;i<n;i++)for(int k=0;k<3;k++){A[i].p[3*k]+=DX;A[i].p[3*k+1]+=DX*.7f;} lo[0]+=DX;hi[0]+=DX;lo[1]+=DX*.7f;hi[1]+=DX*.7f;
  float G=lo[2]>-.5f?lo[2]:0; nf=0; ground(lo[0]-20,lo[1]-20,hi[0]+20,hi[1]+20,G); A[n]=F[0];A[n+1]=F[1];n+=2; float ceil=G+1.7f+9;
  static struct{PrSpot s;PrSlot z;}K[4000];int k=0;
  for(int i=0;i<n-2;i++){ if(A[i].flag||ab(A[i].n[2])>.1f||prMin3(A[i].p[2],A[i].p[5],A[i].p[8])>ceil)continue; PrSlot s[100];int m=prSlots(A+i,s,100);
   for(int j=0;j<2*m;j++){PrSlot*z=s+j/2;int h=j&1;if(h?prHungKind(z)<0:(z->h&0xffff)>49152)continue; int dup=0;for(int q=0;q<k;q++)dup|=(K[q].s.kind>=PR_KINDS)==h&&K[q].z.h==z->h&&ab(K[q].z.x[0]-z->x[0])+ab(K[q].z.x[1]-z->x[1])<.3f;if(dup)continue;
    int c=0;for(int q=0;q<n;q++){PrFace*g=A+q;int out=prMin3(g->p[2],g->p[5],g->p[8])>(h?ceil:G+6.7f);for(int e=0;e<2;e++)out|=prMax3(g->p[e],g->p[3+e],g->p[6+e])<z->x[e]-3.2f||prMin3(g->p[e],g->p[3+e],g->p[6+e])>z->x[e]+3.2f;if(!out)N[c++]=*g;}
    if(c>4000)continue; PrSpot p;PrMesh M={v,ix,nn,0,0,0};if(h?prHang(N,c,z,&p,&M):prStreet(N,c,z,&p))continue;
    int hit=0;for(int q=0;q<k;q++){if((K[q].s.kind>=PR_KINDS)!=h)continue;float x=K[q].s.p[0]-p.p[0],y=K[q].s.p[1]-p.p[1],w=(h?prHung[p.kind-PR_KINDS].s+prHung[K[q].s.kind-PR_KINDS].s:prSize[p.kind].r+prSize[K[q].s.kind].r);hit|=x*x+y*y<w*w;}if(hit)continue;
    K[k].s=p;K[k++].z=*z; if(p.kind<PR_KINDS)prBuild(&M,p.kind,0);else if(p.kind<PR_DRAPE)prBuildHung(&M,p.kind,0);
    int H[3]={b,p.kind,M.nt};fwrite(H,4,3,o);
    for(int t=0;t<3*M.nt;t++){const float*a=v[ix[t]].p;float x=a[0]/PR_SC,y=a[1]/PR_SC,w[3]={p.c*x-p.s*y+p.p[0]-DX,p.s*x+p.c*y+p.p[1]-DX*.7f,a[2]/PR_SC+p.p[2]};fwrite(w,4,3,o);} } } free(A);b++; }
 return fclose(o);}
