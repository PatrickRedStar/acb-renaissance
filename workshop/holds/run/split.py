import re,subprocess,sys
A,C,Y='next/vitals/apply.py','next/vitals/test_tables.c','next/vitals/test_tables.py'
def e(p,rows):
    s=open(p).read()
    for a,b in rows: assert s.count(a)==1,(a,s.count(a)); s=s.replace(a,b)
    open(p,'w').write(s)
e(C,[("    /* A failed index lock is tried again. */\n    frameNo=1000; d.vb=v; failIndex=1; CHECK(!patchOf(&d,0,0,4,0,2) && !heap); failIndex=0; frameNo+=200; CHECK(patchOf(&d,0,0,4,0,2));","    frameNo=1000; d.vb=v; if(retry) {      /* a failed index lock is tried again */\n        failIndex=1; CHECK(!patchOf(&d,0,0,4,0,2) && !heap); failIndex=0; frameNo+=200; CHECK(patchOf(&d,0,0,4,0,2)); return 0; }\n    CHECK(patchOf(&d,0,0,4,0,2));"),
 ("static int ground(void)","static int ground(int retry)"),("a[1][0]=='g' ? ground()","a[1][0]=='g' ? ground(0) : a[1][0]=='r' ? ground(1)")])
e(Y,[("('hair','ground','shaders')","('hair','ground','retry','shaders')")])
