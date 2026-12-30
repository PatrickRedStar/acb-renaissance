#!/bin/bash
# shprep.sh [сколько] [папка кэша] — собрать шейдеры игры заранее (gfx/sh_all + gfx_sh) в кэш драйвера, без запуска игры. Готовые берутся из кэша и второй раз не собираются.
# SRC=папка — только шейдеры из неё (полный путь). KIND=8 рельеф стен, 16 мостовая, 32 листва у камеры (складываются) — собрать и мои варианты. Вместе с каждым собирается и он же с мягкой тенью (SUNEAGER). Кэш по умолчанию — тот, что Steam даёт игре. Процессов: PAR (3), потоки процессора: CPUS (все). Итог: число собранных и метка gfx/out/shprep.stamp
cd "$(dirname "$0")"; LIM=${1:-0}; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; P="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files"; C=${2:-$HOME/.local/share/Steam/steamapps/shadercache/48190/nvidiav1}; W=$S/shprep; PX=$S/testpfx; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"
[ -d "$PX" ] || { echo "нет пробной папки Wine: сначала запустить strandtest.sh"; exit 1; }; cp --remove-destination "$P/lib/wine/dxvk/i386-windows/d3d9.dll" "$PX/drive_c/windows/syswow64/d3d9.dll"
rm -rf "${W:?}"; mkdir -p $W "$C"; python3 - "$G/gfx_sh" $W $LIM <<'Q'
import os,sys,struct,random
g,w,lim=sys.argv[1],sys.argv[2],int(sys.argv[3]); D=os.environ.get('SRC'); F={f:os.path.join(D,f) for f in os.listdir(D)} if D else {f:os.path.join('sh_all',f) for f in os.listdir('sh_all')}; D or [F.setdefault(f,os.path.join(g,f)) for f in os.listdir(g)]; K=sorted(F); random.Random(5).shuffle(K); K=K[:lim] if lim else K; N=int(os.environ.get('PARTN','1300')) if not lim else max(1,lim//3+1)
for i in range(0,len(K),N):
    d=f'{w}/{i//N:02d}'; os.makedirs(d); o=[]
    for f in K[i:i+N]:
        b=open(F[f],'rb').read()
        if len(b)%4==0 and len(b)>12 and b[-4:]==b'\xff\xff\x00\x00': o.append(struct.pack('<2I',int(os.environ.get('KIND','0')),len(b)//4)+b)
    open(d+'/prep.bin','wb').write(b''.join(o))
print('шейдеров',len(K),'частей',-(-len(K)//N))
Q
cd out; [ -f u32s.lib ] || exit 1; clang --target=i686-pc-windows-gnu -isystem $I -O1 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w -DRIPE=0 -DKEYB=0x0a455559 -DPREP=90 -DSUNEAGER -c ../strandtest.c -o sp.obj && lld-link /nodefaultlib /entry:start /subsystem:windows /machine:x86 /largeaddressaware /out:shprep.exe sp.obj u32s.lib k32s.lib || exit 1; for d in $W/??; do cp shprep.exe $d/test.exe; done
cat > $W/run.sh <<Q
export WINEPREFIX=$PX WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe=;winebus.sys=d;d3d9=n" DXVK_LOG_LEVEL=none DXVK_CONFIG="d3d9.samplerAnisotropy=16;d3d9.forceSampleRateShading=True;d3d9.presentInterval=0"
export __GL_SHADER_DISK_CACHE=1 __GL_SHADER_DISK_CACHE_PATH="$C" __GL_SHADER_DISK_CACHE_APP_NAME=steamapp_shader_cache __GL_SHADER_DISK_CACHE_READ_ONLY_APP_NAME="steam_shader_cache;steamapp_merged_shader_cache" __GL_SHADER_DISK_CACHE_SKIP_CLEANUP=1
unset WAYLAND_DISPLAY; ls -d $W/?? | xargs -P ${PAR:-3} -I{} bash -c 'cd {} && timeout 170 "$P/bin/wine" test.exe; true'; timeout 10 "$P/bin/wineserver" -k
Q
sed -i "s#\\\$P/bin/wine\"#$P/bin/wine\"#g" $W/run.sh
t=$(date +%s); env -u DISPLAY -u WAYLAND_DISPLAY -u MANGOHUD -u DXVK_SHADER_CACHE timeout 1500 dbus-run-session -- nice -n ${NICE:-10} taskset -c ${CPUS:-0-15} mutter --headless --wayland --wayland-display=wl-sp-$$ --virtual-monitor 1600x1000 -- bash $W/run.sh > $W/log.txt 2>&1
cat $W/??/out.txt | grep -a "собрано" | awk '{gsub(",","");p+=$3;v+=$5;b+=$10;n++; if(/не успели/)x++} END{print "частей "n+0", пиксельных "p+0", вершинных "v+0", отказов "b+0", не успели "x+0}'; echo "заняло $(( $(date +%s) - t )) с, кэш $(du -sh "$C" | cut -f1)"
[ $LIM = 0 ] && [ -z "$SRC" ] && echo "$(date +%F_%T) $(nvidia-smi --query-gpu=driver_version --format=csv,noheader) $(md5sum "$P/lib/wine/dxvk/i386-windows/d3d9.dll" | cut -c1-12)" > shprep.stamp; true
