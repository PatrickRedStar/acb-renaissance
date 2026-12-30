#!/usr/bin/env bash
# build.sh CLONE BUILD SET : CLONE = this repository, BUILD = --out of tools/next.py, SET = workshop/<build> with maps/ and holds.bin (live/build.sh)
# Extra programs for the lab: stencil.exe (current adapter), stencil_old.exe (before fa60c41), flame_old/new.exe
set -euo pipefail
B="$(cd -- "$(dirname -- "$0")" && pwd -P)"; R="$(realpath "${1:?usage: build.sh CLONE BUILD SET}")"; W="$(realpath "${2:?}")"; SET="$(realpath "${3:?folder with maps and holds.bin}")"; L="$B/lab"
GAME="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"
# BUILD is an output of tools/next.py for CLONE. Copied, because the lab builder writes temporary files into it.
rm -rf "$B/work" "$L"; cp -a "$W" "$B/work"
taskset -c 0-3 nice -n19 python3 -B "$B/mklab.py" "$R" --work "$B/work" --game "$GAME" --lab "$L"
C=(nice -n19 i686-w64-mingw32-gcc -O2 -Wall -Werror -msse2 -mfpmath=sse -static -Wno-unused-function)   # adapter.c before wave2 leaves swPixel unused
"${C[@]}" "$B/src/stone_stencil.c" "$R/tests/adapter.c" -ld3d9 -luser32 -o "$L/stencil.exe"
rm -rf "$B/old"; mkdir "$B/old"
git -C "$R" archive 'fa60c41^' tests/adapter.c next/surfaces | tar -x -C "$B/old"
"${C[@]}" "$B/src/stone_stencil.c" "$B/old/tests/adapter.c" -ld3d9 -luser32 -o "$L/stencil_old.exe"
"${C[@]}" -DAO="\"$R/upstream/gfx/ao_sh.h\"" "$B/src/flame.c" -ld3d9 -luser32 -o "$L/flame_old.exe"
"${C[@]}" -DAO="\"$B/work/gfx/ao_sh.h\"" "$B/src/flame.c" -ld3d9 -luser32 -o "$L/flame_new.exe"
cp "$B/src/launch-guest.sh" "$L/"
for s in eccbb5a1.vs f46bd9c9.vs 546f0258.ps; do cp "$GAME/gfx_sh/$s" "$L/"; done
for t in 4e8ba9ea 22ed1b1d 59f46c5f 2ad49864 60ce713b 9fa29af2 1bb4e1c3 570e5e63 3c525312 b702a80c 5309fd24; do cp "$GAME/gfx_hd/$t.tex" "$L/gfx_hd/"; done
"${C[@]}" "$B/src/layers_gpu.c" -ld3d9 -luser32 -o "$L/layers.exe"
cp "$W/dist/gfx_roma01.dll" "$L/"
"${C[@]}" -DATTACH "$B/src/layers_gpu.c" -ld3d9 -luser32 -o "$L/attach.exe"
"${C[@]}" -Wno-misleading-indentation -Wno-format-truncation -Wno-unused-variable -fno-strict-aliasing -I"$B/src" "$B/src/rome.c" -ld3d9 -luser32 -o "$L/rome.exe"
taskset -c 0-3 nice -n19 python3 -B "$B/modules.py" "$R" "$L"
for s in c16c765e.ps c1463849.ps b20d3b36.vs 1b99ebae.vs 3175fa22.ps 0d278b31.ps; do cp "$GAME/gfx_sh/$s" "$L/"; done
for t in w_570fea68 0b0e13b5 f24cd70c 0973bfdc 8480020e aa762694; do cp "$GAME/gfx_hd/$t.tex" "$L/gfx_hd/"; done
cp "${ACB_BENCH_BASE:-$W/dist/gfx_roma01.dll}" "$L/base.dll"      # the module last verified in the game
mkdir -p "$L/gfx_r01"; cp "$SET/holds.bin" "$L/gfx_r01/"
for p in vs ps; do vkd3d-compiler -x hlsl -b d3dbc -p ${p}_3_0 -e $p "$B/src/shadow.hlsl" -o "$L/shadow.$p"; done
python3 -B "$B/street.py" "$L" "$SET/maps"
python3 -B "$B/street.py" "$L" "$SET/maps" 99ec77c0
# every texture the street props ask for: one missing file switches the whole layer off
grep -h 'prTex\[' "$B/work/gfx/"*.h | grep -o '0x[0-9a-f]*' | while read -r k; do t="$(printf '%08x' "$k").tex"; [[ -f "$L/gfx_hd/$t" ]] || cp "$GAME/gfx_hd/$t" "$L/gfx_hd/"; done
"${C[@]}" -Wno-misleading-indentation -Wno-format-truncation -Wno-unused-variable -fno-strict-aliasing "-DFRAME=2560, H=1440" -I"$B/src" "$B/src/rome.c" -ld3d9 -luser32 -o "$L/rome1440.exe"
