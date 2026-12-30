#!/bin/bash
# cluttest.sh — кустики и дорога (gfx/cluttest.c), без видеокарты
set -e
cd "$(dirname "$0")/out"; I="${MINGW_INC:-/usr/i686-w64-mingw32/include}"; S=${S:-${ACB_TMP:-/tmp/acb-lab}}; D=$S/clt; mkdir -p $D; P="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files"
clang --target=i686-pc-windows-gnu -isystem $I -O1 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -w -DHG=0.24f -DDENS=1.35f -c ../cluttest.c -o clt.obj
lld-link /nodefaultlib /entry:start /subsystem:console /machine:x86 /largeaddressaware /out:$D/clt.exe clt.obj u32s.lib k32s.lib k32p.lib
cd $D; rm -f out.txt; status=0; WINEPREFIX=$S/testpfx WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe=;winebus.sys=d" timeout 40 "$P/bin/wine" clt.exe || status=$?; echo "код $status"; sed "s/^/кустики: /" out.txt; exit "$status"
