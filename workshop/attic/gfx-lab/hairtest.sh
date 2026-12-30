#!/bin/bash
# Волосы без игры: покой, разгон, бег, остановка -> hair_test.jpg (папка S).
cd "$(dirname "$0")/out"; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; D=$S/dt3; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; mkdir -p $D
{ echo 'LIBRARY user32.dll'; echo EXPORTS; printf '%s\n' wsprintfA wvsprintfA@12 PeekMessageA@20 DispatchMessageA@4 CreateWindowExA@48; } > u32f.def; llvm-dlltool -m i386 -k -d u32f.def -l u32f.lib
clang --target=i686-pc-windows-gnu -isystem $I -O1 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w ${KEY:+-DKEY=0x$KEY} -c ../hairtest.c -o ht.obj && lld-link /nodefaultlib /entry:start /subsystem:windows /machine:x86 /out:hairtest.exe ht.obj u32f.lib k32t.lib || exit 1
cp hairtest.exe $D/test.exe; cp gfx_c7.dll $D/; cp ${MESH:-$S/hair.bin} $D/hair.bin; cp "$G/gfx_sh/08821534.vs" $D/m.vs; cp "$G/gfx_sh/3492dc1a.vs" $D/z.vs; cp -u ../hd/${KEY:-6007c3b2}.tex $D/; rm -f "${D:?}"/h?.raw "${D:?}"/out.txt
sed "s|acb-lab/dt|acb-lab/dt3|g; s|d3d9=n,b|d3d9=n|" $S/hl2.sh > $S/hl4.sh
env -u DISPLAY -u WAYLAND_DISPLAY timeout 60 dbus-run-session -- mutter --headless --wayland --wayland-display=wl-ht-$$ --virtual-monitor 1280x720 -- bash $S/hl4.sh >$S/hl4.log 2>&1
cat $D/out.txt; python3 - $D ${OUT:-$S/hair_test.jpg} <<'P'
import sys,os; from PIL import Image
D,o=sys.argv[1:]; im=Image.new("RGB",(1600,900))
for k in range(8):
    p=f"{D}/h{k}.raw"
    if os.path.exists(p): im.paste(Image.frombytes("RGB",(1280,720),open(p,"rb").read(),"raw","BGRX").crop((320,0,960,720)).resize((400,450)),(k%4*400,k//4*450))
im.save(o,quality=92)
P
