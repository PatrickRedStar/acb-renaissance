#!/bin/bash
# HLSL -> gfx/ao_sh.h (массивы байткода)
set -e; cd "$(dirname "$0")"; o=../ao_sh.h; echo "/* сделано gfx/ao/build.sh */" > $o
one(){ cat common.hlsl $1.hlsl > /tmp/ao_$$.hlsl; [ -n "$3" ] && sed -i "1i #define $3" /tmp/ao_$$.hlsl; vkd3d-compiler -x hlsl -b d3dbc -p $2 -e main /tmp/ao_$$.hlsl -o /tmp/ao_$$.bin; python3 -I - /tmp/ao_$$.bin $4 >> $o <<'P'
import sys,struct; b=open(sys.argv[1],'rb').read(); d=struct.unpack('<%dI'%(len(b)//4),b)
if sys.argv[2]=='SfPs': n=len(d); d=[0x90000000 if i and d[i]==0xA0000000 and d[i-1]==0x0200001F else x for i,x in enumerate(d)]; assert d.count(0x90000000)==2      # объёмная карта теней -> плоская
print('static const DWORD %s[] = { %s };'%(sys.argv[2],', '.join('0x%08x'%x for x in d))); print(sys.argv[2],len(d),'слов',file=sys.stderr)
P
}
one wallv vs_3_0 "" WtVS; one sunv vs_3_0 "" SnVS; one sunhv vs_3_0 "" ShVS; one wallp ps_3_0 "" WtPS; one wet ps_3_0 "" WetP; one fire ps_3_0 "" FireP; one fire ps_3_0 NOSOFT FireQ; one firev vs_3_0 "" FireV; one spark ps_3_0 "" SparkP; one pano ps_3_0 "" PanoP; one lmask ps_3_0 "" LtMk; one lray ps_3_0 "" LtRy; one halo ps_3_0 "" LtHa; one lamp ps_3_0 "" LtLs; one lput ps_3_0 "" LtPt; one taa ps_3_0 "" TaP; one taa ps_3_0 NEAR TaN; one tacp ps_3_0 "" TaC; one gidn ps_3_0 "" GiDn; one gi ps_3_0 "" GiPs; one giirr ps_3_0 "" GiIr; one clar ps_3_0 "" ClPs; one grma ps_3_0 "" GrMa; one grmb ps_3_0 "" GrMb; one dofg ps_3_0 "" DfG; one dofc ps_3_0 "" DfC; one grade ps_3_0 "" GrPs; one sky ps_3_0 "" SkPs; one skmix ps_3_0 "" SkMx; one soft ps_3_0 "" SfPs; one softb ps_3_0 "" SfBl; one sunv vs_3_0 DZ SnVZ; one sundz ps_3_0 "" SnDZ; one skyup ps_3_0 "" SkUp; one giblur ps_3_0 "" GiBl; one giapply ps_3_0 "" GiAp; one quad vs_3_0 "" AoVS; one ao ps_3_0 "" AoPS; one blur ps_3_0 "" AoBl; one apply ps_3_0 "" AoAp; one apply ps_3_0 "DBG\n#define DV float4((1 - o).xxx, 1)" AoDb; one apply ps_3_0 "DBG\n#define DV float4(a.y*.1, frac(a.y), a.x, 1)" AoDz; rm -f /tmp/ao_$$.*
vkd3d-compiler -x hlsl -b d3dbc -p ps_3_0 -e main sun.hlsl -o /tmp/ao_$$.bin; python3 -I sunps.py /tmp/ao_$$.bin ../sun_ps.h; rm -f /tmp/ao_$$.*      # врезка в шейдеры игры
