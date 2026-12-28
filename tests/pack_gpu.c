/* Private D3D9 material fixture. Build via pack_lab.py. No game code or assets here. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define REQUIRE(c) do { if (!(c)) { printf("FAIL line=%d %s\n", __LINE__, #c); exit(2); } } while (0)
#define OK(expr) do { HRESULT hr_ = (expr); if (FAILED(hr_)) { \
    printf("FAIL line=%d hr=%08lx %s\n", __LINE__, (DWORD)hr_, #expr); exit(3); } } while (0)

/* The generated fragment is the literal LAYER from tools/overlay_proxy.py.
   The only host services it needs here are a private cwd and a log. */
static void path(char *dest, const char *name) {
    REQUIRE(strlen(name) < MAX_PATH);
    strcpy(dest, name);
}
#define L(fmt,value) printf("loader %s value=%08lx\n", (fmt), (DWORD)(value))
#include "overlay_layer.h"

typedef struct { DWORD diffuse, normal, tail; } Pair;
#include "fixture.h"
typedef IDirect3DDevice9 Device;
typedef IDirect3DTexture9 Texture;
typedef struct {
    BYTE *blob;
    DWORD size, w, h, levels, format, bytes, offset[16];
    Texture *texture;
} Map;
typedef struct { float x,y,z,w,u,v; } Vertex;
enum { COLOR, NORMAL, LIT, PIXELS=SIDE*SIDE };
typedef struct { DWORD color[PIXELS], normal[PIXELS], lit[PIXELS]; } Frame;
static Frame nearFrame[2], farFrame, scratch;
static Device *dev;
static IDirect3DSurface9 *target, *readback;

static DWORD dim(DWORD x, DWORD level) {
    return (x >> level) ? x >> level : 1;
}

static int strip_size(DWORD w,DWORD h) {
    return (w==1024 && h==128) || (w==512 && (h==128 || h==256));
}

static void verify_file(const Map *m, const char *name) {
    FILE *f = fopen(name, "rb");
    BYTE chunk[16384];
    REQUIRE(f != NULL);
    for (DWORD pos=0; pos<m->size;) {
        DWORD n = min(m->size-pos, sizeof(chunk));
        REQUIRE(fread(chunk, 1, n, f) == n && !memcmp(chunk, m->blob+pos, n));
        pos += n;
    }
    REQUIRE(fgetc(f) == EOF && !ferror(f));
    fclose(f);
}

static Map upload(DWORD key, int overlay) {
    Map m = {0};
    char base[64], alt[64];
    sprintf(base, "gfx_hd\\%08lx.tex", key);
    sprintf(alt, "gfx_r01\\%08lx.tex", key);
    REQUIRE(rpMode == (overlay ? RP_ON : RP_BASE));
    m.blob = rpTexture(base, key, &m.size);
    REQUIRE(m.blob && m.size > 20);
    verify_file(&m, overlay ? alt : base); /* Reject a silent fallback. */
    DWORD head[5];
    memcpy(head, m.blob, sizeof(head));
    m.w=head[1]; m.h=head[2]; m.format=head[3]; m.levels=head[4];
    REQUIRE(m.levels >= 2 && m.levels <= 15);
    REQUIRE((m.w >= SIDE && m.h >= SIDE) || strip_size(m.w,m.h));
    REQUIRE(m.format == D3DFMT_DXT1 || m.format == D3DFMT_DXT5);
    m.bytes = m.format == D3DFMT_DXT1 ? 8 : 16;
    Texture *stage = NULL;
    OK(IDirect3DDevice9_CreateTexture(dev, m.w,m.h,m.levels,0,m.format,D3DPOOL_SYSTEMMEM,&stage,NULL));
    OK(IDirect3DDevice9_CreateTexture(dev, m.w,m.h,m.levels,0,m.format,D3DPOOL_DEFAULT,&m.texture,NULL));
    m.offset[0] = 20;
    for (DWORD l=0; l<m.levels; ++l) {
        DWORD pitch = ((dim(m.w,l)+3)/4)*m.bytes, rows = (dim(m.h,l)+3)/4;
        m.offset[l+1] = m.offset[l] + pitch*rows;
        REQUIRE(m.offset[l+1] <= m.size);
        D3DLOCKED_RECT r;
        OK(IDirect3DTexture9_LockRect(stage,l,&r,NULL,0));
        REQUIRE(r.Pitch >= (int)pitch);
        for (DWORD j=0; j<rows; ++j)
            memcpy((BYTE*)r.pBits + j*r.Pitch, m.blob + m.offset[l] + j*pitch, pitch);
        OK(IDirect3DTexture9_UnlockRect(stage,l));
    }
    REQUIRE(m.offset[m.levels] == m.size);
    OK(IDirect3DDevice9_UpdateTexture(dev,(IDirect3DBaseTexture9*)stage,(IDirect3DBaseTexture9*)m.texture));
    IDirect3DTexture9_Release(stage);
    return m;
}

static void check_tail(const Map *a, const Map *b, DWORD tail, int diffuse) {
    REQUIRE(tail > 0 && tail < a->levels && a->size == b->size && !memcmp(a->blob,b->blob,20));
    REQUIRE(memcmp(a->blob+20,b->blob+20,a->offset[1]-20));
    REQUIRE(!memcmp(a->blob+a->offset[tail],b->blob+b->offset[tail],a->size-a->offset[tail]));
    if (diffuse && a->format == D3DFMT_DXT5)
        for (DWORD pos=20; pos<a->size; pos+=16) REQUIRE(!memcmp(a->blob+pos,b->blob+pos,8));
}

/* Independent reference for a 16x16 grid per map and level. The shader never
   sees this data. Endpoints are little-endian 565, selectors are row-major. */
static int expand(int x, int bits) {
    return (x << (8-bits)) | (x >> (2*bits-8));
}
static int channel(DWORD pixel, unsigned shift) {
    return (int)((pixel >> shift) & 255);
}
/* Shared UV grid. Show a centred square of full native strip height.
   A step in virtual pixels moves 1/scale as far in native texels on
   both axes. The textures, sampler and explicit LOD remain unchanged. */
typedef struct { DWORD w,h; } Grid;
static Grid sampling_grid(const Map *a, const Map *b) {
    if (a->w<SIDE || a->h<SIDE || b->w<SIDE || b->h<SIDE) {
        REQUIRE(strip_size(a->w,a->h) && b->w==a->w && b->h==a->h);
        REQUIRE(SIDE%a->h==0);
        DWORD scale=SIDE/a->h;
        return (Grid){scale*a->w,scale*a->h};
    }
    REQUIRE((a->w==b->w && a->h==b->h) || (a->w==2*b->w && a->h==2*b->h) ||
            (b->w==2*a->w && b->h==2*a->h));
    const Map *dense=a->w>=b->w ? a : b;
    return (Grid){dense->w,dense->h};
}
/* The raster covers SIDE grid texels. Point sampling uses floor(uv*size)
   at each pixel centre in the current mip of the map being checked. The
   doubled numerator preserves half-texel offsets without floating-point ties.
   At the 8192 limit the product is below 2^28. */
static DWORD texel(DWORD extent, DWORD size, DWORD pixel) {
    return ((extent-SIDE+2*pixel+1)*size)/(2*extent);
}
static DWORD reference(const Map *m, Grid grid, DWORD level, DWORD col, DWORD row, int fixed) {
    DWORD width = dim(m->w,level), height = dim(m->h,level);
    DWORD x = texel(grid.w,width,col), y = texel(grid.h,height,row);
    REQUIRE(x < width && y < height);
    const BYTE *block = m->blob+m->offset[level] + (y/4*((width+3)/4)+x/4)*m->bytes;
    const BYTE *rgb = block+m->bytes-8;
    int a = rgb[0] | rgb[1]<<8, b = rgb[2] | rgb[3]<<8;
    int i = (int)(4*(y%4)+x%4), sel = (rgb[4+i/4] >> (2*(i%4))) & 3;
    int bc3 = m->bytes == 16;
    if (!bc3 && a <= b && sel == 3) return 0;
    int alpha = 255;
    if (bc3) {
        int j = 3*i/8, code = ((block[2+j] | block[3+j]<<8) >> ((3*i)%8)) & 7;
        int p = block[0], q = block[1], k = p>q ? 7 : 5;
        if (code < 2) alpha = code ? q : p;
        else if (p<=q && code>=6) alpha = code == 6 ? 0 : 255;
        else if (fixed && k==5) {
            /* Alternate fixed-point interpolation observed in the six-value
               table. Endpoints, min/max and all eight-value cases stay exact. */
            int f=((code-1)*16+2)/5;
            alpha=((16-f)*p+f*q+8)/16;
        } else alpha = ((k+1-code)*p+(code-1)*q+k/2)/k;
    }
    DWORD pixel = (DWORD)alpha << 24;
    for (int c=0; c<3; ++c) {
        int shift = c == 2 ? 11 : c*5, bits = c == 1 ? 6 : 5, mask = (1<<bits)-1;
        int u = expand((a>>shift)&mask,bits), v = expand((b>>shift)&mask,bits);
        int value = sel == 0 ? u : sel == 1 ? v : (!bc3 && a<=b) ? (u+v+1)/2
                  : sel == 2 ? (2*u+v+1)/3 : (u+2*v+1)/3;
        if (fixed && c==1 && sel>=2 && (bc3 || a>b)) {
            int f=sel==2?5:11;
            value=((16-f)*u+f*v+8)/16;
        }
        pixel |= (DWORD)value << (8*c);
    }
    return pixel;
}

static unsigned matched_fixed[4], tested_points;
static void probes(const Map *m, Grid grid, DWORD level, const DWORD *image) {
    for (DWORD y=7; y<SIDE; y+=32) for (DWORD x=11; x<SIDE; x+=32) {
        DWORD cpu = reference(m,grid,level,x,y,0), gpu = image[y*SIDE+x];
        ++tested_points;
        for (int k=0; k<=24; k+=8) {
            if (abs(channel(cpu,k)-channel(gpu,k)) > 1) {
                DWORD alt=reference(m,grid,level,x,y,1);
                if(abs(channel(alt,k)-channel(gpu,k))<=1) {
                    matched_fixed[k/8]++;
                    continue;
                }
                printf("FAIL probe fmt=%08lx mip=%lu x=%lu y=%lu cpu=%08lx gpu=%08lx\n",
                       m->format,level,x,y,cpu,gpu);
                exit(4);
            }
        }
    }
}

static void draw(const Vertex quad[4], float level, int ag, int pass, DWORD *dest) {
    float mode[4] = {(float)level, (float)ag, pass == COLOR, pass == NORMAL};
    OK(IDirect3DDevice9_SetPixelShaderConstantF(dev,0,mode,1));
    OK(IDirect3DDevice9_Clear(dev,0,NULL,D3DCLEAR_TARGET,0xfffc01fd,1,0));
    OK(IDirect3DDevice9_BeginScene(dev));
    OK(IDirect3DDevice9_DrawPrimitiveUP(dev,D3DPT_TRIANGLESTRIP,2,quad,sizeof(*quad)));
    OK(IDirect3DDevice9_EndScene(dev));
    OK(IDirect3DDevice9_GetRenderTargetData(dev,target,readback));
    D3DLOCKED_RECT r;
    OK(IDirect3DSurface9_LockRect(readback,&r,NULL,D3DLOCK_READONLY));
    REQUIRE(r.Pitch >= SIDE*4);
    for (int y=0; y<SIDE; ++y) memcpy(dest+y*SIDE,(BYTE*)r.pBits+y*r.Pitch,SIDE*4);
    OK(IDirect3DSurface9_UnlockRect(readback));
}

static void make_quad(Vertex q[4], Grid grid) {
    for (int i=0; i<4; ++i) {
        float sx = (i&1) ? 1.f : -1.f, sy = (i&2) ? 1.f : -1.f;
        q[i] = (Vertex){sx-1.f/SIDE, -sy+1.f/SIDE, .5f, 1,
                       .5f + sx*.5f*SIDE/grid.w, .5f + sy*.5f*SIDE/grid.h};
    }
}
static void capture(const Map maps[2], DWORD level, Frame *f) {
    Grid grid=sampling_grid(&maps[0],&maps[1]);
    int ag = maps[1].format == D3DFMT_DXT5;
    Vertex q[4];
    make_quad(q,grid);
    for (int j=0; j<2; ++j)
        OK(IDirect3DDevice9_SetTexture(dev,j,(IDirect3DBaseTexture9*)maps[j].texture));
    draw(q,level,ag,COLOR,f->color);
    draw(q,level,ag,NORMAL,f->normal);
    draw(q,level,ag,LIT,f->lit);
    probes(&maps[0],grid,level,f->color);
    probes(&maps[1],grid,level,f->normal);
    /* Check the lighting path using raw GPU readback, independently of the BC
       reference. A one-code input rounding error is amplified near z=0. */
    unsigned checked = 0;
    for (int i=0; i<PIXELS; ++i) {
        DWORD col=f->color[i], n=f->normal[i], lit=f->lit[i];
        REQUIRE((lit >> 24) == (col >> 24));
        double x = channel(n,ag ? 24 : 16)/127.5-1, y = channel(n,8)/127.5-1;
        double z2 = 1-x*x-y*y;
        if (z2 < .20) continue;
        double dot = SUN_X*x + SUN_Y*y + SUN_Z*sqrt(z2);
        double gain = .27 + 1.15*(dot<0 ? 0 : dot>1 ? 1 : dot);
        for (int k=0; k<=16; k+=8) {
            int v = (int)(channel(col,k)*gain+.5);
            REQUIRE(abs(channel(lit,k) - min(v,255)) <= 6);
        }
        ++checked;
    }
    REQUIRE(checked >= PIXELS/32);
}

static void preview(DWORD key) {
    char name[64];
    sprintf(name, "pair-%08lx.ppm", key);
    FILE *f = fopen(name,"wb");
    REQUIRE(f && fprintf(f,"P6\n%d %d\n255\n",SIDE*2,SIDE)>0);
    BYTE row[SIDE*3];
    for (int y=0; y<SIDE; ++y) for (int b=0; b<2; ++b) {
        for (int x=0; x<SIDE; ++x) {
            DWORD p = nearFrame[b].lit[y*SIDE+x];
            row[3*x]=p>>16; row[3*x+1]=p>>8; row[3*x+2]=p;
        }
        REQUIRE(fwrite(row,1,sizeof(row),f)==sizeof(row));
    }
    REQUIRE(fclose(f)==0);
}

/* Independent temporal samples. Read the inner 256 square so small maps
   at lower mip can be tested without crossing a clamp boundary. */
#include "motion_metric.h"
enum { MSIDE=256, MAREA=MSIDE*MSIDE, MEASURED=3*MAREA };
#ifdef MATERIAL_MIX
#include "mix_motion.h"
#elif defined(MATERIAL_METAL)
#include "metal_motion.h"
#else
static void run_motion(Pair pair, Map maps[2][2], FILE *report,int cross) {
    static const char *names[]={"near","mid","mip"};
    static BYTE y[5][MAREA],baseline[MEASURED];
    static DWORD first[PIXELS];
    int ag=maps[0][1].format==D3DFMT_DXT5;
    Grid grid=sampling_grid(&maps[0][0],&maps[0][1]);
    for(int j=0;j<2;j++){
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR));
    }
    for(int path=0;path<3;path++){
        Pulse stat[2]={{0,0,0},{0,0,0}};
        unsigned added=0,removed=0;
        for(int b=0;b<2;b++){
            for(int j=0;j<2;j++)
                OK(IDirect3DDevice9_SetTexture(dev,j,(IDirect3DBaseTexture9*)maps[b][j].texture));
            for(int t=0;t<=5;t++) {
                int step=t%5;
                float zoom=path==1?fminf(2.828427f,fminf(grid.w,grid.h)/268.f):1.f;
                float level=path==1?1.5f:path==2?.5f+.5f*step:0.f;
                float phase=path==2?0.f:(float)(step-2);
                /* Holdout: perpendicular pan, off-centre crop, independent LOD phase.
                   The 268 guard leaves all measured pixels inside the same tile. */
                if(cross && path==2)level-=.25f;
                float du=cross?.21f*(1.f-268*zoom/grid.w):0.f;
                float dv=cross?-.18f*(1.f-268*zoom/grid.h):0.f;
                Vertex q[4];make_quad(q,grid);
                for(int i=0;i<4;i++){
                    q[i].u=.5f+du+zoom*(q[i].u-.5f+(cross?.3f:.4f)*phase/grid.w);
                    q[i].v=.5f+dv+zoom*(q[i].v-.5f+(cross?-.4f:.3f)*phase/grid.h);
                }
                draw(q,level,ag,LIT,scratch.lit);
                if(!t)memcpy(first,scratch.lit,sizeof first);
                if(t==5){
                    REQUIRE(!memcmp(first,scratch.lit,sizeof first));
                    break;
                }
                for(int row=0;row<MSIDE;row++)for(int col=0;col<MSIDE;col++){
                    int start=(SIDE-MSIDE)/2;
                    y[t][row*MSIDE+col]=(BYTE)pulse_luma(scratch.lit[(start+row)*SIDE+start+col]);
                }
            }
            for(int step=0;step<3;step++)for(int k=0;k<MAREA;k++){
                unsigned amp=pulse_height(y[step][k],y[step+1][k],y[step+2][k]);
                pulse_record(&stat[b],amp);
                unsigned idx=step*MAREA+k;
                if(b==0)baseline[idx]=(BYTE)amp;
                else{
                    added+=amp>=8&&baseline[idx]<8;
                    removed+=amp<8&&baseline[idx]>=8;
                }
            }
        }
        REQUIRE(stat[1].count+removed==stat[0].count+added);
        REQUIRE(fprintf(report,
            "{\"diffuse\":\"%08lx\",\"normal\":\"%08lx\",\"path\":\"%s\",\"samples\":%d,"
            "\"base\":[%u,%u,%u],\"trial\":[%u,%u,%u],\"added\":%u,\"removed\":%u,\"repeat_changed\":0}\n",
            pair.diffuse,pair.normal,names[path],MEASURED,stat[0].count,stat[0].sum,stat[0].peak,
            stat[1].count,stat[1].sum,stat[1].peak,added,removed)>0);
    }
    REQUIRE(fflush(report)==0);
    for(int j=0;j<2;j++){
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_POINT));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_POINT));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_POINT));
    }
}
#endif


static void exercise(Pair pair, FILE *log, FILE *motion,FILE *cross) {
    Map maps[2][2];
    printf("pair=%08lx:%08lx tail=%lu\n",pair.diffuse,pair.normal,pair.tail);
    for (int b=0; b<2; ++b) {
        rpMode = b ? RP_WAIT : RP_BASE;
        if (b) { rpFinish(1); rpWait(); }
        maps[b][0] = upload(pair.diffuse,b);
        maps[b][1] = upload(pair.normal,b);
    }
    check_tail(&maps[0][0], &maps[1][0], pair.tail, 1);
    check_tail(&maps[0][1], &maps[1][1], pair.tail, 0);
    capture(maps[0],0,&nearFrame[0]);
    capture(maps[1],0,&nearFrame[1]);
    capture(maps[0],pair.tail,&farFrame);
    capture(maps[1],pair.tail,&scratch);
    REQUIRE(!memcmp(&farFrame,&scratch,sizeof(Frame)));
    REQUIRE(memcmp(&farFrame.color,&nearFrame[0].color,sizeof(farFrame.color)));
    for (int b=0; b<2; ++b) {
        capture(maps[b],0,&scratch);
        REQUIRE(!memcmp(&nearFrame[b],&scratch,sizeof(Frame)));
    }
    unsigned color=0, normal=0, lit=0, peak=0;
    unsigned long total=0;
    int ag = maps[0][1].format == D3DFMT_DXT5;
    for (int i=0; i<PIXELS; ++i) {
        DWORD a=nearFrame[0].lit[i], b=nearFrame[1].lit[i];
        REQUIRE((a>>24)==(b>>24));
        color += nearFrame[0].color[i] != nearFrame[1].color[i];
        normal += ((nearFrame[0].normal[i]^nearFrame[1].normal[i]) & (ag?0xff00ff00u:0x00ffff00u)) != 0;
        lit += a != b;
        for (int k=0; k<=16; k+=8) {
            unsigned delta = abs(channel(a,k)-channel(b,k));
            total += delta;
            if (delta>peak) peak=delta;
        }
    }
    printf("near diffuse=%u normal=%u lit=%u peak=%u\n",color,normal,lit,peak);
    REQUIRE(color && normal && lit);
    preview(pair.diffuse);
    REQUIRE(fprintf(log,
        "{\"diffuse\":\"%08lx\",\"normal\":\"%08lx\",\"packing\":\"%s\",\"tail_mip\":%lu,"
        "\"pixels\":%d,\"color_changed\":%u,\"xy_changed\":%u,\"lit_changed\":%u,"
        "\"lit_rgb_mae\":%.6f,\"peak\":%u,\"alpha_changed\":0,\"far_changed\":0,\"repeat_changed\":0}\n",
        pair.diffuse,pair.normal,ag?"AG":"RG",pair.tail,PIXELS,color,normal,lit,total/(3.*PIXELS),peak)>0);
    REQUIRE(fflush(log)==0);
#ifdef MATERIAL_MIX
    (void)motion; (void)cross;
    run_mix(pair,maps);
#elif defined(MATERIAL_METAL)
    (void)motion; (void)cross;
    run_metal(pair,maps);
#else
    run_motion(pair,maps,motion,0);
    run_motion(pair,maps,cross,1);
#endif
    for (int j=0; j<2; ++j) {
        OK(IDirect3DDevice9_SetTexture(dev,j,NULL));
        for (int b=0; b<2; ++b) {
            IDirect3DTexture9_Release(maps[b][j].texture);
            HeapFree(GetProcessHeap(),0,maps[b][j].blob);
        }
    }
}

int main(void) {
    setvbuf(stdout,NULL,_IONBF,0);
    FILE *log = fopen("pack-results.jsonl","w");
    FILE *motion=fopen("motion.jsonl","w");
    FILE *cross=fopen("cross.jsonl","w");
    REQUIRE(log&&motion&&cross);
    HWND h=CreateWindowExA(0,"STATIC","HD01 material test",WS_POPUP|WS_VISIBLE,
                           0,0,SIDE,SIDE,NULL,NULL,GetModuleHandleA(NULL),NULL);
    REQUIRE(h);
    IDirect3D9 *api=Direct3DCreate9(D3D_SDK_VERSION);
    REQUIRE(api);
    D3DPRESENT_PARAMETERS pp={0};
    pp.BackBufferWidth=SIDE; pp.BackBufferHeight=SIDE; pp.Windowed=TRUE;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=h;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    OK(IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,h,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&dev));
    IDirect3DVertexShader9 *vs=NULL;
    IDirect3DPixelShader9 *ps=NULL;
    IDirect3DVertexDeclaration9 *decl=NULL;
    const D3DVERTEXELEMENT9 elements[]={
        {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,0}, D3DDECL_END()};
    OK(IDirect3DDevice9_CreateVertexDeclaration(dev,elements,&decl));
    OK(IDirect3DDevice9_SetVertexDeclaration(dev,decl));
    OK(IDirect3DDevice9_CreateVertexShader(dev,vs_code,&vs));
    OK(IDirect3DDevice9_CreatePixelShader(dev,ps_code,&ps));
    OK(IDirect3DDevice9_SetVertexShader(dev,vs));
    OK(IDirect3DDevice9_SetPixelShader(dev,ps));
    OK(IDirect3DDevice9_CreateRenderTarget(dev,SIDE,SIDE,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&target,NULL));
    OK(IDirect3DDevice9_CreateOffscreenPlainSurface(dev,SIDE,SIDE,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,NULL));
    OK(IDirect3DDevice9_SetRenderTarget(dev,0,target));
    OK(IDirect3DDevice9_SetRenderState(dev,D3DRS_ZENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(dev,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(IDirect3DDevice9_SetRenderState(dev,D3DRS_ALPHABLENDENABLE,FALSE));
    OK(IDirect3DDevice9_SetRenderState(dev,D3DRS_SRGBWRITEENABLE,FALSE));
    for (int j=0; j<2; ++j) {
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MINFILTER,D3DTEXF_POINT));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MAGFILTER,D3DTEXF_POINT));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_MIPFILTER,D3DTEXF_POINT));
        OK(IDirect3DDevice9_SetSamplerState(dev,j,D3DSAMP_SRGBTEXTURE,FALSE));
    }
    for (size_t i=0; i<sizeof(cases)/sizeof(cases[0]); ++i) exercise(cases[i],log,motion,cross);
    REQUIRE(fclose(log)==0 && fclose(motion)==0 && fclose(cross)==0);
    IDirect3DSurface9_Release(readback); IDirect3DSurface9_Release(target);
    IDirect3DVertexShader9_Release(vs); IDirect3DPixelShader9_Release(ps);
    IDirect3DVertexDeclaration9_Release(decl);
    IDirect3DDevice9_Release(dev); IDirect3D9_Release(api);
    DestroyWindow(h);
    printf("probes=%u fixed_BGRA=%u,%u,%u,%u\n",tested_points,
           matched_fixed[0],matched_fixed[1],matched_fixed[2],matched_fixed[3]);
    puts("PASS pack");
    return 0;
}
