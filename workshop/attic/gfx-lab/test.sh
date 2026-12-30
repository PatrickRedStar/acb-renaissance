#!/bin/bash
# Проверка прослойки без игры, на невидимом экране: собрать test.c, запустить в отдельном окружении Windows, показать итог.
cd "$(dirname "$0")/out"; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; D=$S/dt
clang --target=i686-pc-windows-gnu -isystem $I -O1 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w -c ../test.c -o test.obj && lld-link /nodefaultlib /entry:start /subsystem:windows /machine:x86 /out:test.exe test.obj u32t.lib k32t.lib || exit 1
cp test.exe d3d9.dll gfx_g1.dll $D/; echo -n gfx_g1.dll > $D/gfx_auto.txt; rm -f $D/test_out.txt $D/gfx_log.txt
env -u DISPLAY -u WAYLAND_DISPLAY timeout 70 dbus-run-session -- mutter --headless --wayland --wayland-display=wl-test-$$ --virtual-monitor 1280x720 -- bash $S/hl2.sh >$S/hl2.log 2>&1
cat $D/test_out.txt; echo ==; grep -vE "^(VS|PS|TEX) " $D/gfx_log.txt | head -40
