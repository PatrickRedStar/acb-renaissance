#!/bin/bash
# plug.sh исходник имя [-Dопции] — собрать модуль и подгрузить в работающую игру.
set -e; cd "$(dirname "$0")/out"; I="${MINGW_INC:-/mnt/windows-vlc/Strawberry/c/x86_64-w64-mingw32/include}"; s=$1; n=$2; shift 2
k=k32p; { echo "LIBRARY kernel32.dll"; echo EXPORTS; printf '%s\n' GetTickCount@0 GetEnvironmentVariableA@12 SetEnvironmentVariableA@8 CreateFileA@28 ReadFile@20 SetFilePointer@16 WriteFile@20 GetFileSize@8 CloseHandle@4 GetProcessHeap@0 HeapAlloc@12 HeapFree@12 VirtualProtect@16 GetFileAttributesA@4 InitializeCriticalSection@4 EnterCriticalSection@4 LeaveCriticalSection@4 GetModuleFileNameA@12; } > $k.def; llvm-dlltool -m i386 -k -d $k.def -l $k.lib
clang --target=i686-pc-windows-gnu -isystem "$I" -O2 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -Wall -Wno-ignored-attributes -Wno-pragma-pack "$@" -c ../$s.c -o $n.obj
printf "LIBRARY $n.dll\nEXPORTS\nAttach\n" > $n.def; lld-link /dll /nodefaultlib /entry:DllMain /machine:x86 /def:$n.def /out:$n.dll $n.obj $k.lib; ls -la $n.dll
