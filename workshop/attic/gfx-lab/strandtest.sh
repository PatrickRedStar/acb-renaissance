#!/bin/bash
# Пряди без игры -> strand_test.jpg. ALL=1 — ещё и правка всех известных шейдеров. Сверху как было, снизу с прядями.
cd "$(dirname "$0")/out"; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; D=$S/dts; PX=$S/testpfx; P="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files"; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; mkdir -p $D
imp(){ n=$1; o=$2; shift 2; { echo "LIBRARY $n.dll"; echo EXPORTS; printf '%s\n' "$@"; } > $o.def; llvm-dlltool -m i386 -k -d $o.def -l $o.lib; }
imp user32 u32s wsprintfA wvsprintfA@12 PeekMessageA@20 DispatchMessageA@4 CreateWindowExA@48
imp kernel32 k32s LoadLibraryA@4 GetProcAddress@8 GetFileAttributesA@4 ExitProcess@4 Sleep@4 GetTickCount@0 GetEnvironmentVariableA@12 SetEnvironmentVariableA@8 CreateFileA@28 ReadFile@20 SetFilePointer@16 WriteFile@20 GetFileSize@8 CloseHandle@4 GetProcessHeap@0 HeapAlloc@12 HeapFree@12 VirtualProtect@16 CreateThread@24 GetModuleFileNameA@12 GetProcessTimes@20 GetCurrentProcess@0 InitializeCriticalSection@4 EnterCriticalSection@4 LeaveCriticalSection@4
[ -n "$LAYER" ] && set -- "$@" -DLAYER
clang --target=i686-pc-windows-gnu -isystem $I -O1 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w -DRIPE=${RIPE:-0} -DKEYB=${KEYB:-0x0a455559} "$@" -c ../${SRC:-strandtest}.c -o st.obj && lld-link /nodefaultlib /entry:start /subsystem:windows /machine:x86 /map:strandtest.map /out:strandtest.exe st.obj u32s.lib k32s.lib || exit 1
[ -d $PX ] || { mkdir -p $PX/dosdevices; cp -rL --reflink=auto "$P/share/default_pfx/drive_c" $PX/; cp "$P"/share/default_pfx/*.reg $PX/; ln -s ../drive_c $PX/dosdevices/c:; ln -s / $PX/dosdevices/z:; cp --remove-destination "$P/lib/wine/dxvk/i386-windows/d3d9.dll" $PX/drive_c/windows/syswow64/d3d9.dll; }
cp strandtest.exe $D/test.exe; cp "$G/gfx_sh/08821534.vs" $D/a.vs; cp "$G/gfx_sh/4d76bef0.vs" $D/b.vs; [ -L $D/gfx_hd ] && unlink $D/gfx_hd; mkdir -p $D/gfx_hd; for k in c7f31236 464f1673 0a455559 6eecc40c $(printf %08x ${KEYB:-0x0a455559}); do cp -u ../hd/$k.tex ../hd/s_$k.tex $D/gfx_hd/; done; cp -u ../hd/h_*.tex $D/gfx_hd/; rm -f $D/d3d9.dll $D/gfx_log.txt $D/gfx_auto.txt
[ -n "$LAYER" ] && { cp d3d9.dll $D/; echo -n $LAYER > $D/gfx_auto.txt; cp $LAYER $D/; rm -rf $D/gfx_sh; cp -r "$G/gfx_sh" $D/; python3 -I - $D/gfx_hd <<'Q'
import glob,struct,sys,zlib
o=[]
for f in glob.glob(sys.argv[1]+"/[0-9a-f]*.tex"):
    b=open(f,"rb").read(); _,w,h,c,m=struct.unpack("<4s4I",b[:20]); o.append((zlib.crc32(b[20:20+w*h//(2 if c==0x31545844 else 1)]),int(f[-12:-4],16)))
open(sys.argv[1]+"/index.bin","wb").write(b"".join(struct.pack("<2I",*x) for x in sorted(o)))
Q
}
cp "$G/gfx_sh/f1f1d15e.vs" $D/sky.vs; cp "$G/gfx_sh/c1463849.ps" $D/sky.ps; cp ../sky_lut.raw $D/; cp -u ../hd/d3962e3a.tex $D/gfx_hd/; cp "$G/gfx_sh/c16c765e.ps" $D/lut.ps; cp "$G/gfx_sh/2a58c40c.ps" $D/ov.ps; cp "$G/gfx_sh/ca5031d5.ps" $D/cp.ps; cp "$G/gfx_sh/6a6f1dc4.vs" $D/post.vs
if [[ " $* " == *" -DSKYT"* || " $* " == *" -DRSTT"* ]]; then
    cloud=../hd/cloud.bin
    [ -f "$cloud" ] || cloud="$G/gfx_hd/cloud.bin"
    cp "$cloud" "$D/gfx_hd/cloud.bin" || exit 1
fi
if [[ " $* " == *" -DDOFT "* ]]; then cp "$G/gfx_sh/${DOFPS:-bb35ca11}.ps" "$D/dof.ps" || exit 1; fi
rm -f "${D:?}"/s.raw "${D:?}"/out.txt "${D:?}"/all.bin
[ -n "$ALL" ] && python3 -I - "$G/gfx_sh" $D/all.bin <<'Q'
import os,sys,struct
o=open(sys.argv[2],"wb")
for f in sorted(os.listdir(sys.argv[1])): b=open(sys.argv[1]+"/"+f,"rb").read(); o.write(struct.pack("<I",len(b)//4)+b)
Q
cat > $S/hls.sh <<Q
export WINEPREFIX=$PX WINEDEBUG=${WD:--all} WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe=;winebus.sys=d;d3d9=n" DXVK_LOG_LEVEL=info DXVK_LOG_PATH=${DLP:-none} DXVK_CONFIG="d3d9.forceSampleRateShading=${SRS:-True};d3d9.presentInterval=0${DXC}"
unset WAYLAND_DISPLAY; cd $D; timeout ${TLIM:-50} taskset -c ${CPUS:-4-7} "$P/bin/wine" test.exe; echo "КОД \$?"; timeout 10 "$P/bin/wineserver" -k
Q
env -u DISPLAY -u WAYLAND_DISPLAY -u MANGOHUD timeout $((${TLIM:-50} + 15)) dbus-run-session -- nice -n 10 mutter --headless --wayland --wayland-display=wl-st-$$ --virtual-monitor 1600x1000 -- bash $S/hls.sh >$S/hls.log 2>&1
cat $D/out.txt; python3 -I -c "
from PIL import Image; import os
p='$D/s.raw'
if os.path.exists(p): Image.frombytes('RGB',(1500,1000),open(p,'rb').read(),'raw','BGRX').save('$S/strand_test.jpg',quality=93)
else: print('снимка нет')"
if [[ " $* " == *" -DSKYT"* || " $* " == *" -DTEART "* || " $* " == *" -DSUNZT "* || " $* " == *" -DSMT "* ]]; then grep -aqx 'КОД 0' "$S/hls.log" || exit 1; fi
