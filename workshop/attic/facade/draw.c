/* draw IN W H F cam(3) at(3) > ppm. IN: nt, then per triangle 9 pos, 6 uv, tex, 3 colour; ntex, then w,h,rgb floats. Sun with shadow. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
typedef struct{float p[9],uv[6];int t;float c[3];}Tri;
static Tri*T;static int n;static float*Z;static int*I;static float*B;
static void norm(float*a){float l=sqrtf(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);for(int i=0;i<3;i++)a[i]/=l;}
static void crs(const float*a,const float*b,float*o){o[0]=a[1]*b[2]-a[2]*b[1];o[1]=a[2]*b[0]-a[0]*b[2];o[2]=a[0]*b[1]-a[1]*b[0];}
static float dot(const float*a,const float*b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static void ras(const float*cam,const float*r,const float*u,const float*f,float F,int W,int H,float*Z,int*I,float*B){
 for(int i=0;i<W*H;i++)Z[i]=1e9f;
 for(int k=0;k<n;k++){float x[3],y[3],z[3];for(int j=0;j<3;j++){float d[3];for(int q=0;q<3;q++)d[q]=T[k].p[3*j+q]-cam[q];z[j]=dot(d,f);x[j]=W*.5f+F*dot(d,r)/z[j];y[j]=H*.5f-F*dot(d,u)/z[j];}
  if(z[0]<.1f||z[1]<.1f||z[2]<.1f)continue;float D=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0]);if(fabsf(D)<1e-6f)continue;
  int x0=fmaxf(0,fminf(x[0],fminf(x[1],x[2]))),x1=fminf(W-1,fmaxf(x[0],fmaxf(x[1],x[2]))),y0=fmaxf(0,fminf(y[0],fminf(y[1],y[2]))),y1=fminf(H-1,fmaxf(y[0],fmaxf(y[1],y[2])));
  for(int v=y0;v<=y1;v++)for(int h=x0;h<=x1;h++){float X=h+.5f,Y=v+.5f,b=((X-x[0])*(y[2]-y[0])-(x[2]-x[0])*(Y-y[0]))/D,c=((x[1]-x[0])*(Y-y[0])-(X-x[0])*(y[1]-y[0]))/D,a=1-b-c;if(a<0||b<0||c<0)continue;
   float w=a/z[0]+b/z[1]+c/z[2],d=1/w;int o=v*W+h;if(d<Z[o]){Z[o]=d;if(I){I[o]=k;B[2*o]=b/z[1]*d;B[2*o+1]=c/z[2]*d;}}}}}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");fread(&n,4,1,f);T=malloc(n*sizeof*T);fread(T,sizeof*T,n,f);int nt;fread(&nt,4,1,f);float**tx=malloc(nt*8);int(*ts)[2]=malloc(nt*8);for(int i=0;i<nt;i++){fread(ts[i],4,2,f);tx[i]=malloc(12*ts[i][0]*ts[i][1]);fread(tx[i],12,ts[i][0]*ts[i][1],f);}
 int W=atoi(v[2]),H=atoi(v[3]);float F=atof(v[4]),cam[3],at[3],fw[3],r[3],u[3],up[3]={0,0,1};for(int i=0;i<3;i++){cam[i]=atof(v[5+i]);at[i]=atof(v[8+i]);fw[i]=at[i]-cam[i];}norm(fw);crs(fw,up,r);norm(r);crs(r,fw,u);
 Z=malloc(4*W*H);I=malloc(4*W*H);B=malloc(8*W*H);memset(I,-1,4*W*H);ras(cam,r,u,fw,F,W,H,Z,I,B);
 float L[3]={-fw[0]*.7f+r[0]*.6f,-fw[1]*.7f+r[1]*.6f,1.f};norm(L);int S=4000;float lc[3],lf[3]={-L[0],-L[1],-L[2]},lr[3],lu[3];for(int i=0;i<3;i++)lc[i]=at[i]+L[i]*60;crs(lf,up,lr);norm(lr);crs(lr,lf,lu);float*SZ=malloc(4*S*S),SF=S*60/12.f;ras(lc,lr,lu,lf,SF,S,S,SZ,0,0);
 printf("P6 %d %d 255\n",W,H);for(int o=0;o<W*H;o++){float q[3]={.36,.46,.6};if(I[o]>=0){Tri*t=T+I[o];float b=B[2*o],e=B[2*o+1],a=1-b-e,P[3],e1[3],e2[3],N[3],d[3];for(int i=0;i<3;i++){P[i]=a*t->p[i]+b*t->p[3+i]+e*t->p[6+i];e1[i]=t->p[3+i]-t->p[i];e2[i]=t->p[6+i]-t->p[i];}crs(e1,e2,N);norm(N);for(int i=0;i<3;i++)d[i]=cam[i]-P[i];if(dot(N,d)<0)for(int i=0;i<3;i++)N[i]=-N[i];
  float m[3];for(int i=0;i<3;i++)m[i]=P[i]+N[i]*.01f-lc[i];float z=dot(m,lf);int sx=S*.5f+SF*dot(m,lr)/z,sy=S*.5f-SF*dot(m,lu)/z;float lit=fmaxf(0,dot(N,L));if(sx>=0&&sy>=0&&sx<S&&sy<S&&SZ[sy*S+sx]<z-.01f)lit=0;
  float col[3]={1,1,1};if(t->t>=0){float U=a*t->uv[0]+b*t->uv[2]+e*t->uv[4],V=a*t->uv[1]+b*t->uv[3]+e*t->uv[5];int w=ts[t->t][0],h=ts[t->t][1];int x=(int)((U-floorf(U))*w)%w,y=(int)((V-floorf(V))*h)%h;memcpy(col,tx[t->t]+3*(y*w+x),12);}
  for(int i=0;i<3;i++)q[i]=col[i]*t->c[i]*1.7f*(lit*(i==0?1.5f:i==1?1.3f:1.f)+(.42f+.12f*N[2])*(i==0?.8f:i==1?.9f:1.1f));}
  for(int i=0;i<3;i++)putchar((int)(255*powf(fminf(1,q[i]),1/2.2f)));}}
