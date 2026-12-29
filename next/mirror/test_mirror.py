"""camRead as shipped, given the real camera and its mirror image in the water at every tilt: only the real one may pass, with the same matrix as before."""
from pathlib import Path
import importlib.util, math, subprocess, tempfile, unittest
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]
spec=importlib.util.spec_from_file_location('mirror_apply',HERE/'apply.py'); ap=importlib.util.module_from_spec(spec); spec.loader.exec_module(ap)
MAIN=r'''
#include <stdio.h>
#include <math.h>
typedef int Dev; static float C[52],E_[4];
#define IDirect3DDevice9_GetVertexShaderConstantF(d,a,p,n) (__builtin_memcpy(p,C,(n)*16),0)
#define IDirect3DDevice9_GetPixelShaderConstantF(d,a,p,n) (__builtin_memcpy(p,E_,16),0)
%s
int main(void){ int real=0,mirror=0,n=0; float far=0;
    for(int t=-80;t<=80;t+=2) for(int y=0;y<360;y+=30) for(int h=1;h<8;h++) for(int m=0;m<2;m++){      /* tilt, heading, eye over the water at 0 */
        float a=t*.0174533f,b=y*.0174533f,e[3]={91,-147,.3f*h},R[3][3]={{-sinf(b),cosf(b),0},{-cosf(b)*sinf(a),-sinf(b)*sinf(a),cosf(a)},{cosf(b)*cosf(a),sinf(b)*cosf(a),sinf(a)}},k[3]={1.36f,2.4f,1},o[12],r[4],s=.5f;
        for(int j=0;j<3;j++) R[0][j]=-R[0][j];
        for(int i=0;i<52;i++) C[i]=0; for(int i=0;i<3;i++) C[32+5*i]=s; C[35]=60; C[39]=-90; C[43]=1;      /* an object of half size, set aside */
        for(int i=0;i<3;i++){ float V[4]; for(int j=0;j<3;j++) V[j]=R[i][j]*k[i]; V[3]=-(V[0]*e[0]+V[1]*e[1]+V[2]*e[2]); if(m) V[2]=-V[2]; float *c=C+(i==2?12:4*i); for(int j=0;j<3;j++) c[j]=V[j]*s; c[3]=V[0]*60-V[1]*90+V[2]+V[3]; }
        C[48]=(e[0]-60)/s; C[49]=(e[1]+90)/s; C[50]=(e[2]-1)/s; for(int j=0;j<3;j++) E_[j]=e[j];
        int ok=camRead(0,o,r); n+=!m; if(m) mirror+=ok; else { real+=ok; for(int i=0;i<3;i++) for(int j=0;j<3;j++) far=fmaxf(far,fabsf(o[4*i+j]-R[i][j]*k[i])); } }
    printf("%%d %%d %%d %%d",n,real,mirror,(int)(far*1e6f)); return 0; }
'''


def reader(text):      # camRead alone, without the log of the debug build
    a=text.index('static int camRead('); return text[a:text.index('\n}\n',a)+3]


class Mirror(unittest.TestCase):
    def test_only_the_real_camera(self):
        with tempfile.TemporaryDirectory() as t:
            t=Path(t); g=t/'g'; g.mkdir(); src=(ROOT/'upstream/y8/wet.h').read_text(); (g/'wet.h').write_text(src); ap.apply(g); got=[]
            for name,text in (('old',src),('new',(g/'wet.h').read_text())):
                (t/(name+'.c')).write_text(MAIN%reader(text)); subprocess.run(['cc','-O1','-w','-o',t/name,t/(name+'.c'),'-lm'],check=True); got.append([int(x) for x in subprocess.run([t/name],stdout=subprocess.PIPE,check=True).stdout.split()])
            (n,r0,m0,_),(_,r1,m1,far)=got; print('cameras %d: real %d>%d, mirrored taken for real %d>%d'%(n,r0,r1,m0,m1))
            self.assertEqual((r0,r1,m1),(n,n,0)); self.assertGreater(m0,50); self.assertLess(far,100)


if __name__=='__main__': unittest.main()
