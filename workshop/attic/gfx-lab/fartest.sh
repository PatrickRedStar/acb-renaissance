#!/bin/bash
# Земля вдали без игры: снимки до/после в far_test.jpg (папка S).
cd "$(dirname "$0")/out"; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; D=$S/dt2; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; mkdir -p $D
{ echo 'LIBRARY user32.dll'; echo EXPORTS; printf '%s\n' wsprintfA wvsprintfA@12 PeekMessageA@20 DispatchMessageA@4 CreateWindowExA@48; } > u32f.def; llvm-dlltool -m i386 -k -d u32f.def -l u32f.lib
clang --target=i686-pc-windows-gnu -isystem $I -O1 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w -c ../fartest.c -o ft.obj && lld-link /nodefaultlib /entry:start /subsystem:windows /machine:x86 /out:fartest.exe ft.obj u32f.lib k32t.lib || exit 1
cp fartest.exe $D/test.exe; cp gfx_c7.dll $D/; cp "$G/gfx_sh/eccbb5a1.vs" $D/a.vs; cp "$G/gfx_sh/546f0258.ps" $D/a.ps; cp "$G/gfx_sh/ac5955d7.ps" $D/b.ps; for k in 40724184 58cfcca4 3e141609 a81d52d0 06c54876 ec862f5e e57fbd8f c09da60f 85263ca4 46561fda; do cp -u ../hd/$k.tex $D/; done; rm -f "${D:?}"/s???.raw "${D:?}"/out.txt
sed "s|acb-lab/dt|acb-lab/dt2|g; s|d3d9=n,b|d3d9=n|" $S/hl2.sh > $S/hl3.sh
env -u DISPLAY -u WAYLAND_DISPLAY timeout 60 dbus-run-session -- mutter --headless --wayland --wayland-display=wl-ft-$$ --virtual-monitor 1280x720 -- bash $S/hl3.sh >$S/hl3.log 2>&1
cat $D/out.txt; python3 - $D $S/far_test.jpg <<'P'
import sys,os; from PIL import Image
D,o=sys.argv[1:]; im=Image.new("RGB",(1280*2,360*6))
for s in range(2):
    for q in range(3):
        for k in range(2):
            p=f"{D}/s{k}{s}{q}.raw"
            if os.path.exists(p): im.paste(Image.frombytes("RGB",(1280,720),open(p,"rb").read(),"raw","BGRX").crop((0,180,1280,540)),(1280*k,360*(s*3+q)))
im.resize((1600,1350),Image.LANCZOS).save(o,quality=92)
P
