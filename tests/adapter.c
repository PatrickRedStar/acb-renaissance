/* Test bridge for the exact adapter header compiled into the plugin. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <string.h>
typedef IDirect3DDevice9 Dev;
static int frameNo;
static float ab(float x) { return fabsf(x); }
static float sq(float x) { return sqrtf(x); }
/* Keep expected counts independent of the production resolution planner.
   At subdivision D each source face yields (D+1)(D+2)/2 vertices and D² faces. */
#if defined(ROOF_TEST)
enum { faces=216, expected_vertices=33048, expected_faces=55296, expected_bit=1 }; /* D=16 */
#define TARGET_NORMAL 0xc3e1033cu
#define TARGET_KEY 0xfc1f7b74u
#elif defined(TRIM2_TEST)
enum { faces=76, expected_vertices=33060, expected_faces=59584, expected_bit=64 }; /* D=28 */
#define TARGET_NORMAL 0xd8486d16u
#define TARGET_KEY 0x9f798707u
#elif defined(TRIM1_TEST)
enum { faces=160, expected_vertices=33600, expected_faces=57760, expected_bit=128 }; /* D=19 */
#define TARGET_NORMAL 0x6bd034a2u
#define TARGET_KEY 0x8e294ee9u
#elif defined(DOOR2_TEST)
enum { faces=336, expected_vertices=30576, expected_faces=48384, expected_bit=256 }; /* D=12 */
#define TARGET_NORMAL 0xaa5cbaedu
#define TARGET_KEY 0x0567e7f1u
#elif defined(ORNAMENT_TEST)
enum { faces=88, expected_vertices=33264, expected_faces=59488, expected_bit=512 }; /* D=26 */
#define TARGET_NORMAL 0xde07949bu
#define TARGET_KEY 0xb1ac1478u
#elif defined(CASTLE_TEST)
enum { faces=42, expected_vertices=32760, expected_faces=60648, expected_bit=1024 }; /* D=38 */
#define TARGET_NORMAL 0x54413647u
#define TARGET_KEY 0x3d35fddau
#elif defined(WOODDOOR_TEST)
enum { faces=84, expected_vertices=34104, expected_faces=61236, expected_bit=2048 }; /* D=27 */
#define TARGET_NORMAL 0x46be990du
#define TARGET_KEY 0x56fe7441u
#elif defined(RDOOR_TEST)
enum { faces=112, expected_vertices=33600, expected_faces=59248, expected_bit=4096 }; /* D=23 */
#define TARGET_NORMAL 0x18164e9fu
#define TARGET_KEY 0x8737c7d1u
#elif defined(RTRIM_TEST) || defined(RTRIMC_TEST)
#ifdef RTRIMC_TEST
enum { faces=126, expected_vertices=31878, expected_faces=55566, expected_bit=65536 }; /* D=21 */
#else
enum { faces=152, expected_vertices=31920, expected_faces=54872, expected_bit=65536 }; /* D=19 */
#endif
#define TARGET_NORMAL 0xa1afe833u
#define TARGET_KEY 0xc28cbda0u
#elif defined(FRONTON_TEST) || defined(FRONTONC_TEST)
enum { faces=555, expected_vertices=30525, expected_faces=44955, expected_bit=32768 }; /* D=9 */
#define TARGET_NORMAL 0xa6ad4fdbu
#define TARGET_KEY 0x5df42f6cu
#elif defined(DECO_TEST) || defined(DECOC_TEST)
enum { faces=64, expected_vertices=33792, expected_faces=61504, expected_bit=16384 }; /* D=31 */
#define TARGET_NORMAL 0x2adde00au
#define TARGET_KEY 0x0c66edeeu
#elif defined(CORNICE_TEST) || defined(CORNICEC_TEST)
enum { faces=270, expected_vertices=32400, expected_faces=52920, expected_bit=8192 }; /* D=14 */
#define TARGET_NORMAL 0xd584afbcu
#define TARGET_KEY 0x99ec77c0u
#elif defined(DOOR_TEST)
enum { faces=22, expected_vertices=26950, expected_faces=50688, expected_bit=32 }; /* D=48 */
#define TARGET_NORMAL 0x678e2727u
#define TARGET_KEY 0xf1349b86u
#elif defined(EAVES_TEST)
enum { faces=236, expected_vertices=32096, expected_faces=53100, expected_bit=16 }; /* D=15 */
#define TARGET_NORMAL 0xc0998276u
#define TARGET_KEY 0xa9ad9535u
#elif defined(BASESTONE_TEST)
enum { faces=238, expected_vertices=32368, expected_faces=53550, expected_bit=4 }; /* D=15 */
#define TARGET_NORMAL 0xf56101c5u
#define TARGET_KEY 0x8cf6cf8cu
#elif defined(MARBLE_TEST)
enum { faces=54, expected_vertices=34020, expected_faces=62424, expected_bit=8 }; /* D=34 */
#define TARGET_NORMAL 0x600bb116u
#define TARGET_KEY 0x4ca101b6u
#else
enum { faces=28, expected_vertices=34300, expected_faces=64512, expected_bit=2 }; /* D=48 */
#define TARGET_NORMAL 0x37b3f468u
#define TARGET_KEY 0x0ee03349u
#endif
static unsigned submits;
#ifdef RTRIM_TEST
static unsigned badReports, badSize;
#endif
static HRESULT base(Dev*d,D3DPRIMITIVETYPE t,INT b,UINT mi,UINT nv,UINT s,UINT n) {
    if(t!=D3DPT_TRIANGLELIST || b || mi || nv!=expected_vertices || s || n!=expected_faces) return E_FAIL;
    submits++;
    return IDirect3DDevice9_DrawIndexedPrimitive(d,t,b,mi,nv,s,n);
}
static void Log(const char *fmt,...) {
    va_list args;
    va_start(args,fmt);
#ifdef RTRIM_TEST
    char row[160];
    va_list copy;
    va_copy(copy,args);
    vsnprintf(row,sizeof row,fmt,copy);
    va_end(copy);
    if(!strncmp(row,"STONE code=14 ",14)) {
        badReports++;
        badSize=!strcmp(row,"STONE code=14 frame=77 a=15 b=3 key=5df42f6c");
    }
#endif
    vprintf(fmt,args);
    va_end(args);
    puts("");
    fflush(stdout);
}
static char dir[MAX_PATH];
#include "../next/surfaces/stone_d9.h"
#ifdef RTRIM_TEST
/* Only the standalone adapter is faulted. The later DLL wall pass keeps
   its normal height file, mesh key and dedicated timing ring. */
int stone_bad_height(Dev *d, IDirect3DTexture9 *bad, int frame, UINT nv) {
    const DWORD key=0x5df42f6cu;
    int k=swClass(0xa6ad4fdbu,key);
    if(k!=15 || sw.badMaps!=(frame==77 ? 0u : (1u<<k))) return 0;
    SwSlot *ready=NULL;
    for(int i=0;i<SW_SLOTS;i++)
        if(sw.slot[i].input.count && sw.slot[i].key==TARGET_KEY) ready=sw.slot+i;
    if(!ready || !ready->vb || !ready->ib || ready->done!=faces ||
       sw.drawnKeys!=expected_bit || ready->seen!=frame-1) return 0;
    IDirect3DVertexBuffer9 *vb=ready->vb;
    IDirect3DIndexBuffer9 *ib=ready->ib;
    unsigned before=submits;
    HRESULT result=E_FAIL;
    frameNo=frame;
    if(swDraw(d,bad,0,0,nv,0,faces,key,&result) || result!=E_FAIL || submits!=before) return 0;
    const SwStat *z=sw.stats+k;
    return !sw.error && sw.badMaps==(1u<<k) && z->invalid==1 && z->candidate==1 &&
           !z->drawn && badReports==1 && badSize && ready->key==TARGET_KEY &&
           ready->vb==vb && ready->ib==ib && ready->input.count && ready->done==faces;
}
#endif
int stone_test(Dev *d, IDirect3DTexture9 *height, int frame, UINT nv, HRESULT *result) {
    (void)swPixel; /* used by walls.h only */
    frameNo=frame;
    if(frame==1) {
        int kind=swClass(TARGET_NORMAL,TARGET_KEY);
        if(kind<0 || kind>=SW_KINDS || (1u<<kind)!=expected_bit) return -1;
        swInit(d);
    }
    int hit=swDraw(d,height,0,0,nv,0,faces,TARGET_KEY,result);
    if(frame==80) {
        printf("STONE successful=%u submitted=%u\n",sw.drawn,submits);
        const SwStat *stats=&sw.stats[swClass(TARGET_NORMAL,TARGET_KEY)];
        if(sw.drawn!=submits || sw.error || sw.drawnKeys!=expected_bit || sw.litKeys!=expected_bit ||
           stats->candidate!=80 || stats->render!=2 || stats->drawn!=sw.drawn ||
           stats->pace.n[SW_DRAW]!=sw.drawn || !stats->pace.n[SW_STRONG]) hit=-1;
#if defined(ROOF_TEST)
        /* Both a built rim and a successful submitted draw are required. */
        if((sw.logged&0x18000)!=0x18000) hit=-1;
#else
        if(sw.logged&0x18000) hit=-1;
#endif
#ifdef TRIM2_TEST
        /* The first 80 frames deliberately use a different elevation map. */
        if(sw.mouldReady || sw.mouldReported!=sw.mould) hit=-1;
#endif
#ifdef RTRIM_TEST
        if(sw.badMaps!=(1u<<15) || badReports!=1 || !badSize) hit=-1;
        swInit(d);
        if(sw.dev!=d || sw.mode!=2 || sw.badMaps || sw.stagedKey || sw.error) hit=-1;
#endif
        swRelease();
    }
    return hit;
}

#if defined(CORNICE_TEST) || defined(CORNICEC_TEST)
/* Save evidence before swRelease clears the independently rebuilt slot. */
unsigned cornice_vertices;
/* The mesh keeps the winding of the game, so any culling of the game fits it.
   One frame each: a placement gets its relief once a frame.
   A different parent index buffer must miss the fully populated cache. */
static int cornice_guards(Dev *d,IDirect3DTexture9 *map,UINT nv) {
    unsigned prior=submits;
    HRESULT r=E_FAIL;
    int ok=1;
    for(DWORD cull=D3DCULL_NONE;cull<=D3DCULL_CW;cull++){
        DWORD actual=0;
        frameNo++;
        if(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,cull) ||
           !swDraw(d,map,0,0,nv,0,faces,TARGET_KEY,&r) || r || submits!=++prior ||
           IDirect3DDevice9_GetRenderState(d,D3DRS_CULLMODE,&actual) || actual!=cull) ok=0;
    }
    if(IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_CCW) || !ok) return 0;
    r=E_FAIL;
    IDirect3DIndexBuffer9 *original=NULL,*partial=NULL;
    void *a=NULL,*b=NULL;
    const UINT bytes=faces*6;
    if(IDirect3DDevice9_GetIndices(d,&original) || !original) return 0;
    if(IDirect3DDevice9_CreateIndexBuffer(d,bytes+6,0,D3DFMT_INDEX16,D3DPOOL_MANAGED,&partial,NULL) ||
       IDirect3DIndexBuffer9_Lock(original,0,bytes,&a,D3DLOCK_READONLY) ||
       IDirect3DIndexBuffer9_Lock(partial,0,bytes+6,&b,0)) ok=0;
    if(ok){ memcpy(b,a,bytes); memcpy((BYTE*)b+bytes,a,6); }
    if(a && IDirect3DIndexBuffer9_Unlock(original)) ok=0;
    if(b && IDirect3DIndexBuffer9_Unlock(partial)) ok=0;
    frameNo++;
    if(ok && (IDirect3DDevice9_SetIndices(d,partial) ||
              swDraw(d,map,0,0,nv,0,faces,TARGET_KEY,&r) || submits!=prior || r!=E_FAIL)) ok=0;
    if(IDirect3DDevice9_SetIndices(d,original)) ok=0;
    if(partial) IDirect3DIndexBuffer9_Release(partial);
    IDirect3DIndexBuffer9_Release(original);
    return ok && !sw.error && (sw.stats[sw.kind].details&0x180u)==0x80u;
}
#endif
#if defined(ROOF_TEST) || defined(DOOR_TEST) || defined(DOOR2_TEST) || defined(CORNICE_TEST) || defined(CORNICEC_TEST) || defined(TRIM2_TEST)
/* Each comparison starts with an empty cache. Require
   an actual full-weight submission, independently of the 80 main frames. */
int stone_sample(Dev *d, IDirect3DTexture9 *height, int step, UINT nv) {
    frameNo=step;
    if(step==1) swInit(d);
    HRESULT result=E_FAIL;
    unsigned prior=submits;
    int hit=swDraw(d,height,0,0,nv,0,faces,TARGET_KEY,&result);
    if(sw.error || submits!=prior+(unsigned)hit || (hit && FAILED(result))) return -1;
    if(!hit || sw.stats[swClass(TARGET_NORMAL,TARGET_KEY)].pace.peak<1000) return 0;
#ifdef TRIM2_TEST
    if(sw.mould) {
        if(!sw.mouldReady || !sw.mouldReported || swHeight(SW_MOULD_KEY,NULL)!=sw.mouldMap)return -1;
    } else if(sw.mouldReady || sw.mouldReported)return -1;
#endif
#if defined(CORNICE_TEST) || defined(CORNICEC_TEST)
    unsigned matched=0;
    cornice_vertices=0;
    for(unsigned i=0;i<SW_SLOTS;i++) {
        const SwSlot *c=sw.slot+i;
        if(!c->input.count || c->key!=TARGET_KEY) continue;
        if(c->plan.vertices!=expected_vertices || c->overhang>expected_vertices) return -1;
        ++matched;
        cornice_vertices=c->overhang;
    }
    const unsigned built_drawn=(1u<<20)|(1u<<21);
    if(matched!=1 || sw.drawnKeys!=expected_bit || (sw.logged&((1u<<18)|(1u<<19))) ||
       (sw.logged&built_drawn)!=(cornice_vertices?built_drawn:0u)) return -1;
    if(cornice_vertices && !cornice_guards(d,height,nv)) return -1;
#endif
    swRelease();
    return 1;
}
#endif
