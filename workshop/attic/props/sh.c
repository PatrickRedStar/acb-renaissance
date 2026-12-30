#define main main_
#include "test_props.c"
#undef main
int main(int c,char**a){ float e[3]={atof(a[1]),atof(a[2]),atof(a[3])};int k;float p[3],cs,sn,x,y,G;FILE*o=fopen("sh.bin","wb");while(scanf("%d %f %f %f %f %f %f %f %f",&k,p,p+1,p+2,&cs,&sn,&x,&y,&G)==9){if(k>=PR_KINDS)continue;PrSpot s={{p[0],p[1],p[2]},cs,sn,{0,0},k};PrSlot z={0};z.x[0]=x;z.x[1]=y;float dx=p[0]-x,dy=p[1]-y,l=sqrtf(dx*dx+dy*dy);z.n[0]=dx/l;z.n[1]=dy/l;V q[12];prShadow(q,&s,&z,e,1,.03f);fwrite(q,32,12,o);}}
