#!/usr/bin/env python3
"""Exercise the D3D9 lab's real UV and BC lookup code on a CPU. No local assets."""
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from pack_lab import SIDE, compatible_grid, inspect_map, lighting


HERE = Path(__file__).resolve().parent
HEADER = r'''
#include <assert.h>
#include <math.h>
#include <stdint.h>
#define REQUIRE assert
typedef uint32_t DWORD;
typedef uint8_t BYTE;
typedef struct { BYTE *blob; DWORD w,h,bytes,offset[16]; } Map;
typedef struct { float x,y,z,w,u,v; } Vertex;
'''
DRIVER = r'''
/* Interpolate the actual quad in screen space, independent of texel().
   D3D9 integer pixel centres are half a pixel inside the shifted quad. */
static double uv(Vertex q[4], int axis, DWORD i) {
    double start = axis ? (1-q[0].y)*SIDE/2 : (1+q[0].x)*SIDE/2;
    double end = axis ? (1-q[2].y)*SIDE/2 : (1+q[1].x)*SIDE/2;
    double lo = axis ? q[0].v : q[0].u, hi = axis ? q[2].v : q[1].u;
    assert(start==-.5 && end==SIDE-.5);
    return lo+(hi-lo)*(i-start)/(end-start);
}
static void check_grid(DWORD width, DWORD height, DWORD scale) {
    Map dense={.w=width,.h=height}, small={.w=width/scale,.h=height/scale};
    Grid forward=sampling_grid(&dense,&small), reverse=sampling_grid(&small,&dense);
    assert(forward.w==width && forward.h==height);
    assert(reverse.w==forward.w && reverse.h==forward.h);
    Vertex q[4];
    make_quad(q,reverse);
    for (int axis=0;axis<2;axis++) {
        DWORD length=axis ? height : width;
        for (DWORD i=0;i<SIDE;i++) {
            double coord=uv(q,axis,i);
            assert(coord==.5+(i+.5-SIDE*.5)/length);
            for (DWORD level=0;level<14;level++) {
                DWORD size=dim(length/scale,level);
                DWORD result=texel(length,size,i);
                assert(result<size && result==(DWORD)(coord*size));
                assert(result<coord*size); /* no exact boundary */
                if (scale==1) assert(result==(((length-SIDE)/2+i)>>level));
            }
        }
    }
}
static void check_strip(DWORD width, DWORD height, DWORD scale) {
    Map strip={.w=width,.h=height};
    Grid grid=sampling_grid(&strip,&strip);
    Vertex q[4];
    make_quad(q,grid);
    assert(grid.w==scale*width && grid.h==scale*height && grid.h==SIDE);
    DWORD left=(width-height)/2;
    for (DWORD i=0;i<SIDE;++i) {
        double u=uv(q,0,i), v=uv(q,1,i);
        assert(u*width==left+(i+.5)/scale && v*height==(i+.5)/scale);
        for (DWORD l=0;l<=10;++l) {
            DWORD w=dim(width,l), h=dim(height,l);
            DWORD x=texel(grid.w,w,i), y=texel(grid.h,h,i);
            assert(x==((left+i/scale)>>l) && y==((i/scale)>>l));
            assert(x<u*w && u*w<x+1 && y<v*h && v*h<y+1);
        }
    }
    /* Use the actual perspective-free motion quad. Check every pose on
       both paths, including the border of the coarsest bilinear footprint. */
    for(int cross=0;cross<2;cross++) for(int path=0;path<3;path++) {
        double previous[2]={0};
        for(int step=0;step<5;step++){
            double level=motion_quad(q,grid,path,cross,step);
            double zoom=path==1?512./268:1.;
            for(int axis=0;axis<2;axis++){
                DWORD size=axis?height:width;
                double start=uv(q,axis,128)*size,end=uv(q,axis,383)*size;
                double margin=(1u<<(unsigned)ceil(level))*.5;
                assert(start>margin && end<size-margin);
                assert(fabs((end-start)/255.-zoom/scale)<1.e-5);
                double pan=cross?(axis?-.4:.3):(axis?.3:.4);
                double delta=path==2?0.:pan*zoom/scale;
                if(step)assert(fabs(start-previous[axis]-delta)<1.e-4);
                previous[axis]=start;
            }
        }
    }
}
static void check_half_bc3(DWORD level) {
    /* A synthetic alpha field with a different value in every adjacent BC3
       block. The independent oracle addresses the shared 2048 diffuse crop. */
    static BYTE blob[20+1024*1024];
    Map dense={.w=2048,.h=2048}, small={.blob=blob,.w=1024,.h=1024,.bytes=16};
    Grid forward=sampling_grid(&dense,&small), reverse=sampling_grid(&small,&dense);
    small.offset[level]=20;
    DWORD blocks=(1024>>level)/4;
    for (DWORD y=0;y<blocks;y++) for (DWORD x=0;x<blocks;x++)
        blob[20+16*(y*blocks+x)]=(BYTE)(13*x+29*y);
    for (DWORD j=0;j<SIDE;++j) for (DWORD i=0;i<SIDE;++i) {
        DWORD x=(768+i)>>(level+3), y=(768+j)>>(level+3);
        DWORD p=reference(&small,forward,level,i,j,0);
        assert(p==reference(&small,reverse,level,i,j,0));
        assert(channel(p,24)==(BYTE)(13*x+29*y));
    }
}
int main(void) {
    for (DWORD w=SIDE;w<=8192;w*=2) for (DWORD h=SIDE;h<=8192;h*=2) {
        check_grid(w,h,1);
        if (w>=1024 && h>=1024) check_grid(w,h,2);
    }
    check_half_bc3(0);
    check_half_bc3(3);
    check_strip(1024,128,4);
    check_strip(512,128,4);
    check_strip(512,256,2);
    assert(!strip_size(512,64) && !strip_size(1024,256) && !strip_size(256,512));
    return 0;
}
'''


class TestPackLab(unittest.TestCase):
    def test_motion_light_matches_cpu_readback(self):
        for sun in ((.9,-.3,.32),(-.9,.3,.32),(.28,.64,.71)):
            constants, shader = lighting(sun)
            for axis, value in zip('XYZ',sun):
                self.assertIn(f'#define SUN_{axis} ({value})\n', constants)
            self.assertIn('dot(n, float3('+', '.join(map(str,sun))+'))', shader)
        self.assertEqual(lighting(None),lighting((.9,-.3,.32)))
        for invalid in ((0,0,0),(1,1,1),('1',0,0),(1,0),(1,0,float('nan'))):
            with self.assertRaises(ValueError):
                lighting(invalid)

    def test_allowed_grids(self):
        diffuse = dict(width=2048, height=2048)
        self.assertTrue(compatible_grid(diffuse, diffuse))
        self.assertTrue(compatible_grid(diffuse, dict(width=1024, height=1024)))
        self.assertTrue(compatible_grid(diffuse, dict(width=4096, height=4096)))
        strip = dict(width=1024, height=128)
        self.assertTrue(compatible_grid(strip, strip))
        self.assertFalse(compatible_grid(strip, dict(width=2048, height=256)))
        for height in (128,256):
            row=dict(width=512, height=height)
            self.assertTrue(compatible_grid(row,row))
            for w,h in ((1024,2*height),(512,height//2),(height,512),(512,2*height)):
                other=dict(width=w,height=h)
                self.assertFalse(compatible_grid(row,other))
                self.assertFalse(compatible_grid(other,row))
        for w,h in ((512,64),(1024,256),(256,512),(512,192)):
            row=dict(width=w,height=h)
            self.assertFalse(compatible_grid(row,row))
        for width, height in ((1024, 2048), (2048, 1024), (512, 512), (8192, 8192)):
            self.assertFalse(compatible_grid(diffuse, dict(width=width, height=height)))

    def test_native_strip_header_and_tail(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)
            old,new=folder/'old',folder/'new'
            for path in (old,new,folder/'gfx_hd',folder/'gfx_r01'):
                path.mkdir()
            for h in (128,256,64,192):
                header=struct.pack('<4sII4sI',b'HD01',512,h,b'DXT1',2)
                level=bytes(512*h//2)
                tail=bytes(512*h//8)
                (old/'deadbeef.tex').write_bytes(header+level+tail)
                args=folder,old,new,'deadbeef','diffuse',None
                out=new/'deadbeef.tex'
                out.write_bytes(header+b'x'+level[1:]+tail)
                if h in (128,256):
                    self.assertEqual(inspect_map(*args)['changed'],[0])
                    out.write_bytes(header+b'x'+level[1:]+b'x'+tail[1:])
                with self.assertRaises(ValueError):
                    inspect_map(*args)

    def test_native_lookup(self):
        source = (HERE / 'pack_gpu.c').read_text(encoding='utf-8')
        parts = [HEADER, f'#define SIDE {SIDE}\n']
        for start, end in (('static DWORD dim(', 'static void verify_file('),
                           ('static int expand(', 'static unsigned matched_fixed'),
                           ('static void make_quad(', 'static void capture(')):
            parts.append(source[source.index(start):source.index(end)])
        motion = source[source.index('static void run_motion('):]
        quad = motion[motion.index('float zoom='):motion.index('draw(q,level,ag,LIT')]
        parts.extend(['static float motion_quad(Vertex q[4], Grid grid, int path, int cross, int step){',
                      quad.replace('Vertex q[4];',''), 'return level;}'])
        with tempfile.TemporaryDirectory() as name:
            path = Path(name)
            (path / 'test.c').write_text(''.join(parts)+DRIVER, encoding='utf-8')
            subprocess.run(['clang', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
                            '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            'test.c', '-lm', '-o', 'check'], cwd=path, check=True)
            subprocess.run(['./check'], cwd=path, check=True)


if __name__ == '__main__':
    unittest.main()
