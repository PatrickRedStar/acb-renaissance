# real-clock copy of the current layer in rt/
P="$(cd "$(dirname "$0")/../../../next/props" && pwd)"; cd "$(cd "$(dirname "$0")" && pwd)"/; mkdir -p rt; : > vis.txt; cp $P/*.h $P/test_draw.c live.c rt/
python3 - <<'P'
s=open('rt/test_draw.c').read();a='static unsigned long long tsc(void) { return 0; }';assert a in s
s=s.replace(a,'#include <time.h>\nstatic unsigned long long tsc(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (t.tv_sec*1000000000ull + t.tv_nsec)*47/10; }').replace('#define MS 1000','#define MS 4700000ull');open('rt/test_draw.c','w').write(s)
P
python3 - <<'P'
s=open('rt/props_d9.h').read();a='pr.why[hung][r]++; prTried[prJob.at]';assert s.count(a)==1
s=s.replace(a,'SPOT(hung, r, &prJob.slot, prJob.foot); '+a).replace('static void prWork(','static void SPOT(int hung, int r, const PrSlot *z, float g);\nstatic void prWork(',1);b='if (hung ? prHungKind(z) < 0 : prSeldom(z)) {';assert b in s
s=s.replace(b,b+' if (!hung) SPOT(0, 98, z, z->top > 5 ? 4.4f : z->bottom);').replace('if (r) { pr.wait[hung][r]++;','if (r) { if (!hung) SPOT(0, 97 + 2*(r == PR_WNONE), z, 4.4f); pr.wait[hung][r]++;')
open('rt/props_d9.h','w').write(s)
s=open('rt/live.c').read()
s=s.replace('static double now(void)','''FILE*SPF; static int SR[2][PR_REASONS]; static float EYE[3];
static void SPOT(int hung,int r,const PrSlot*z,float g){float d[3],l=0,h;for(int i=0;i<3;i++){float p=i<2?z->x[i]+z->n[i]*.5f:g+(hung?2.5f:.6f);d[i]=p-EYE[i];l+=d[i]*d[i];}l=sqrtf(l);for(int i=0;i<3;i++)d[i]/=l;{extern FILE*SPF;if(SPF)fprintf(SPF,"%d %d %f %f %f %f %f\\n",hung,r,z->x[0],z->x[1],g,z->n[0],z->n[1]);}if(d[0]*z->n[0]+d[1]*z->n[1]<0&&prRay(pr.f,pr.nf,EYE,d,l,&h)<0&&r<PR_REASONS)SR[hung][r]++;}
static double now(void)''',1).replace('  prRelease();frameNo=5000;','  memcpy(EYE,c,12);if(SPF)fclose(SPF);SPF=0;if(av[1][0]==104){char q[20];sprintf(q,"sp%d.txt",sc);SPF=fopen(q,"w");}memset(SR,0,sizeof SR);prRelease();frameNo=5000;')
s=s.replace('  free(P);free(F_)','  for(int h=0;h<2;h++){printf("VIS%s",h?"hang":"street");for(int i=0;i<PR_REASONS;i++)printf(" %s=%d",nm[i],SR[h][i]);puts("");}\n  free(P);free(F_)');open('rt/live.c','w').write(s)
P
clang -std=gnu11 -O2 -w -Irt rt/live.c -lm -o rlive && for f in here.bin city.bin; do taskset -c 12-15 nice -n19 ./rlive $f 2700 | tee -a vis.txt | grep "scene\|frame 2700\|seen" | paste - - - | sed 's/faces.*frame 2700://' ; done | tee last.txt
awk '{for(i=1;i<=NF;i++){if($i=="seen")s+=$(i+1);if($i=="best_view"){b+=$(i+1);if($(i+1)>=12)g++}if($i=="worst"&&$(i+1)>w)w=$(i+1);if($i=="props")p+=$(i-1)}n++}END{printf "MEAN props %.1f seen %.1f best_view %.1f, streets with 12 in one view %d of %d, worst %d us\n",p/n,s/n,b/n,g,n,w}' last.txt
for k in street hang; do grep VIS$k vis.txt | tr ' ' '\n' | grep = | awk -F= -v k=$k '{a[$1]+=$2}END{printf "%s:",k;for(i in a)printf " %s=%d",i,a[i];print ""}'; done
