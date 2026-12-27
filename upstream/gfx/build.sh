#!/bin/bash
# Сборка прослойки d3d9.dll (clang + lld, заголовки mingw с диска Windows).
set -e; cd "$(dirname "$0")"; mkdir -p out; cd out
I="${MINGW_INC:-/mnt/windows-vlc/Strawberry/c/x86_64-w64-mingw32/include}"
imp(){ n=$1; shift; { echo "LIBRARY $n.dll"; echo EXPORTS; printf '%s\n' "$@"; } > $n.def; llvm-dlltool -m i386 -k -d $n.def -l $n.lib; }
imp kernel32 GetLastError@0 GetCurrentThreadId@0 GetCurrentProcessId@0 GetModuleHandleA@4 GetSystemTimeAsFileTime@4 QueryPerformanceFrequency@4 QueryPerformanceCounter@4 CreateFileMappingA@24 MapViewOfFile@20 LoadLibraryA@4 GetProcAddress@8 VirtualProtect@16 GetModuleFileNameA@12 GetFileAttributesA@4 DeleteFileA@4 CreateFileA@28 WriteFile@20 CloseHandle@4 GetSystemDirectoryA@8 GetPrivateProfileIntA@16 GetTickCount@0 GetProcessHeap@0 HeapAlloc@12 HeapFree@12 ReadFile@20 GetFileSize@8 CreateThread@24 CreateSemaphoreA@16 ReleaseSemaphore@12 WaitForSingleObject@8 Sleep@4 InitializeCriticalSection@4 EnterCriticalSection@4 LeaveCriticalSection@4 FindFirstFileA@8 FindNextFileA@8 FindClose@4
imp user32 wvsprintfA@12 CallWindowProcA@20 CallWindowProcW@20 SetWindowLongA@12 SetWindowLongW@12 SetWindowPos@28 IsWindowUnicode@4
clang -msse2 -mfpmath=sse --target=i686-pc-windows-gnu -isystem "$I" -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -mstackrealign -Wall -Wno-ignored-attributes -Wno-pragma-pack -c ../d3d9.c -o d.obj
printf 'LIBRARY d3d9.dll\nEXPORTS\nDirect3DCreate9\nDirect3DCreate9Ex\nD3DPERF_BeginEvent\nD3DPERF_EndEvent\nD3DPERF_SetMarker\nD3DPERF_SetRegion\nD3DPERF_QueryRepeatFrame\nD3DPERF_SetOptions\nD3DPERF_GetStatus\n' > d.def
lld-link /timestamp:0 /dll /nodefaultlib /entry:DllMain /machine:x86 /def:d.def /out:d3d9.dll d.obj kernel32.lib user32.lib
cp d3d9.dll ../d3d9.dll
cd ..
sha256sum d3d9.dll > d3d9.dll.sha256
cat d3d9.dll.sha256
