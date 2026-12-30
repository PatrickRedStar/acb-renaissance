#!/bin/bash
# loadtest.sh ПАПКА [слой.dll] — прогон gfx/loadtest.c над выборкой из ai_textures/mkload.py; листы -> ПАПКА/list_N.jpg
cd "$(dirname "$0")/out"; D=$(realpath "$1"); L=${2:-d3d9.dll}; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; PX=$S/testpfx; P="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files"
clang --target=i686-pc-windows-gnu -isystem $I -O1 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w $LF -c ../loadtest.c -o ld.obj && lld-link /nodefaultlib /entry:start /subsystem:windows /machine:x86 /largeaddressaware /out:$D/test.exe ld.obj u32s.lib k32s.lib || exit 1
cp $L $D/d3d9.dll; rm -f $D/out.txt $D/s.raw $D/gfx_log.txt $D/list_*.jpg
cat > $D/run.sh <<Q
export WINEPREFIX=$PX WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe=;winebus.sys=d;d3d9=n" DXVK_LOG_LEVEL=info DXVK_CONFIG="d3d9.presentInterval=0"
unset WAYLAND_DISPLAY; cd $D; timeout 45 taskset -c 4-7 "$P/bin/wine" test.exe; echo "КОД \$?"; timeout 10 "$P/bin/wineserver" -k
Q
env -u DISPLAY -u WAYLAND_DISPLAY -u MANGOHUD timeout 58 dbus-run-session -- nice -n 10 mutter --headless --wayland --wayland-display=wl-ld-$$ --virtual-monitor 1600x1000 -- bash $D/run.sh >$D/run.log 2>&1
cat $D/out.txt; grep -a "КОД" $D/run.log; grep -aE "HD |ошибка" $D/gfx_log.txt | tail -4
python3 -I -c "
from PIL import Image; import os; b=open('$D/s.raw','rb').read(); [Image.frombytes('RGB',(1500,1000),b[i*6000000:(i+1)*6000000],'raw','BGRX').save('$D/list_%d.jpg'%i,quality=90) for i in range(len(b)//6000000)]"
