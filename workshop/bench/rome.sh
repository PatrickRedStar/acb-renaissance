#!/usr/bin/env bash
# All runs of rome.exe on the server: layer on, switched off, module built without the layer. Then rome.py compares.
set -euo pipefail
cd -- "$(dirname -- "$0")"; F=gfx_roma01.dll; j=()
r1() { j+=("rome1440.exe $*"); }
r() { j+=("rome.exe $*"); }
r g-on grade12 sky.dll; r g-off grade12 sky.dll ACB_GRADE; r g-no grade12 sky_no_grade.dll; r g-night grade23 sky.dll; r g-nightoff grade23 sky.dll ACB_GRADE
r b-on bank $F; r b-off bank $F ACB_BANKTEXT; r b-no bank no_banktext.dll
r a-on arch $F; r a-off arch $F ACB_HOUSES; r a-no arch no_houses.dll; r as-on archshared $F; r as-off archshared $F ACB_HOUSES
r l-on plain $F; r l-off plain $F ACB_HOUSES; r l-no plain no_houses.dll
r s-on street $F; r s-on2 street $F; r s-nohang street $F ACB_HANGING; r s-nostreet street $F ACB_PROPS; r s-off street $F ACB_PROPS-ACB_HANGING; r s-no street no_props.dll
# city: a real street; base.dll is the module last verified in the game
r c-none city none; r c-on city $F; r c-on2 city $F; r c-base city base.dll
r c-nostone city $F ACB_STONE; r c-noplaster city $F ACB_PLASTER; r c-noholds city $F ACB_HOLDS; r c-nohouses city $F ACB_HOUSES; r c-noprops city $F ACB_PROPS; r c-nohang city $F ACB_HANGING
r c-off city $F ACB_STONE-ACB_PLASTER-ACB_HOLDS-ACB_HOUSES-ACB_PROPS-ACB_HANGING; r c-bstone city base.dll ACB_STONE; r c-bplaster city base.dll ACB_PLASTER
r c-xplaster city no_plaster.dll; r c-xholds city no_holds.dll; r c-xhouses city no_houses.dll ACB_HOLDS; r c-hoho city $F ACB_HOUSES-ACB_HOLDS; r c-xprops city no_props.dll; r c-prha city $F ACB_PROPS-ACB_HANGING
r c-full cityfull $F; r c-half cityhalf $F; r c-halfoff cityhalf $F ACB_STONE; r c-halfbase cityhalf base.dll
# w-MODULE[-SWITCH]: CPU time, a walk with a second pass of all houses, every tenth house from a program unknown to the module.
# v-MODULE[-SWITCH]: GPU time, the same walk with the frame resolved and the GPU kept busy. MODS picks the modules, ALL the ones measured layer by layer.
for x in ${MODS:-}; do n=${x%%.*}; r w-$n citywalk2000x $x; r v-$n citywalk1600rg $x; [[ $x != none ]] || continue
    r w-$n-again citywalk2000x $x; r w-$n-STONE citywalk300x $x ACB_STONE; [[ " ${ALL:-base.dll $F} " == *" $x "* ]] || continue
    for y in PLASTER HOLDS HOUSES PROPS HANGING SHADE STONE; do [[ $x$y != base.dllHOLDS && ( $y != SHADE || $x == new.dll ) ]] || continue; [[ $y == STONE ]] || r w-$n-$y citywalk2000x $x ACB_$y; [[ $x == base.dll || $y == STONE ]] || r v-$n-$y citywalk1600rg $x ACB_$y; done
    a=ACB_STONE-ACB_PLASTER-ACB_HOLDS-ACB_HOUSES-ACB_PROPS-ACB_HANGING-ACB_SHADE; r w-$n-all citywalk2000x $x $a; r v-$n-all citywalk1600rg $x $a; r v-$n-again citywalk1600rg $x; done
# p-*: picture and new switches of build11, frame resolved
P=cityn2200r; r p-b11 $P b11.dll; r w-b11 citywalk1500x b11.dll; r v-b11 citywalk1500rg b11.dll; for x in $F base.dll; do r w-${x%%.*} citywalk1500x $x; r v-${x%%.*} citywalk1500rg $x; done
r p-b10 $P $F; for y in SHADE CONTACT SHADOW STREAKS; do r p-b11-$y $P b11.dll ACB_$y; done; r p-none $P none; r v-none citywalk1500rg none; r w-none citywalk1500x none
# n-*: the candidate N with its switches off, longer, because maps and props arrive slowly
N=${N:-b13.dll}; r n-on cityn3500r $N; r n-cpu citywalk3000x $N; r n-gpu citywalk3000rg $N; r n-b10 cityn3500r $F; for y in SHADE CONTACT SHADOW STREAKS PROPS HOLDS; do r n-$y cityn3500r $N ACB_$y; done; r n-on2 cityn3500r $N
# u-*: a new build of the candidate: sun patch, props and their shadows, times
r u-on cityn3500r $N; r u-corner cityn3500rt $N; r u-gpu citywalk3000rg $N; r u-cpu citywalk3000x $N; r u-cornerSHADOW cityn3500rt $N ACB_SHADOW; r u-SHADOW cityn3500r $N ACB_SHADOW
# x-*: the props and only their own shadows (z: houses cast none)
r x-on cityn3000rtz $N; r x-off cityn3000rtz $N ACB_SHADOW; r x-b14 cityn3000rtz b14.dll
for y in HANGING SHADE CONTACT PROPS; do r xx-$y cityn3000rtz $N ACB_$y; done
r soak-smoke citysoak40h $N; r soak-plain citysoak600 $N
# the candidate (f12) against build 12c at the owner's size; ls-: low sun; soakc-: street changes
for m in f12 c12; do for y in "" SHADE; do r1 cs-gpu-$m$y citywalk1500rg $m.dll ${y:+ACB_$y}; r1 cs-still-$m$y cityn1500r $m.dll ${y:+ACB_$y}; done; r1 cs-cpu-$m citywalk1500x $m.dll; r1 cs-watch-$m citywalk900rf $m.dll; done
for y in "" SHADOW_SHARP; do r lb-f12$y cityn900rjb f12.dll ${y:+ACB_$y}; done; r lb-c12 cityn900rjb c12.dll
# a candidate (A) against the build before it (B): aa-: owner's size; ab-: its switches, the corner, low sun; ac-: street changes
A=${A:-g14}; B=${B:-g13}
for m in $A $B; do r1 aa-gpu-$m citywalk1500rg $m.dll; r1 aa-cpu-$m citywalk1500x $m.dll; r1 aa-still-$m cityn3500r $m.dll; r1 aa-mv-$m citywalk2332r $m.dll; done
for y in "" SHADOW_CELL LANTERNS.1 CLOTH.1 HANGING; do r ab-$A-$y cityn3500r $A.dll ${y:+ACB_$y}; done; for m in $A $B; do r ab-corner-$m cityn3000rtz $m.dll; r ab-low-$m cityn900rjb $m.dll; done; r ab-$B cityn3500r $B.dll; r ab-low-$A-CELL cityn900rjb $A.dll ACB_SHADOW_CELL
r1 ad-still-$A cityn3500r $A.dll; r1 ad-mv-$A citywalk2332r $A.dll;
r ac-$A citysoak500qw $A.dll; r ac-fill-$A citysoak150hm $A.dll
# build14b (h14) against build14 (g14), same maps: be-: owner's size; bf-: corner, low sun, every frame; bg-: street changes
for m in h14 g14; do r1 be-gpu-$m citywalk1500rg $m.dll; r1 be-cpu-$m citywalk1500x $m.dll; r1 be-still-$m cityn3500r $m.dll; r1 be-mv-$m citywalk2332r $m.dll; done
r bf-corner-h14 cityn3000rtz h14.dll; r bf-low-h14 cityn900rjb h14.dll; for m in h14 g14; do r1 bf-watch-$m citywalk900rf $m.dll; done
r bg-h14 citysoak150qw h14.dll; r bg-fill-h14 citysoak150hm h14.dll
# bh-: who draws the dark patch on the relief panel (1200,680) of build14 in motion
r1 bh-none citywalk2332r none; for y in SHADOW_CELL SHADOW STONE HOUSES; do r1 bh-g14-$y citywalk2332r g14.dll ACB_$y; done
# bi-: build14c (i14): the module of 14b, one new meadow map of the seven is in the street
r1 bi-still-i14 cityn3500r i14.dll; r1 bi-mv-i14 citywalk2332r i14.dll
# bj-: the relief under panels and glass: before (sbase), after (sfix), before without b54b631 (ssun)
# bn-: the final module (fix), the plane taken by the wall normal
for m in fix; do r1 bn-mv-$m citywalk2332r $m.dll; r1 bn-still-$m cityn3500r $m.dll; r1 bn-lip-$m citylip $m.dll; r1 bn-gpu-$m citywalk1500rg $m.dll; done; r1 bn-lip-sbase citylip sbase.dll
for m in sfix sbase; do r1 bj-mv-$m citywalk2332r $m.dll; r1 bj-gpu-$m citywalk1500rg $m.dll; r1 bj-still-$m cityn3500r $m.dll; done; r1 bj-mv-ssun citywalk2332r ssun.dll
# mv-: the saved frame is one where the camera has just moved, 2 m from the start and in the open (frame 900 or 1500 stands at a wall)
for m in f12 c12; do r1 mv-$m citywalk2332r $m.dll; done; r1 mv-f12SHADE citywalk2332r f12.dll ACB_SHADE
for t in "" t; do for y in "" SHADOW_SHARP SHADOW; do r ls-low$t-f12$y cityn900rj$t f12.dll ${y:+ACB_$y}; done; r ls-low$t-c12 cityn900rj$t c12.dll; done
r soakc-c12 citysoak500qw c12.dll; r soakc-f12 citysoak500qw f12.dll
r soakh-threads citysoak420hm f12.dll
r leak-none citysoak60q none; r leak-nonesame citysoak60qw none; r leak-same citysoak60qw $N; r leak-b10same citysoak60qw $F; r leak-b08same citysoak60qw base.dll; for y in STONE HOLDS HOUSES PROPS PLASTER SHADOW; do r leak-$y citysoak60qw $N ACB_$y; done
for m in none base.dll $F $N; do r mem-${m%.dll}-managed cityn1500r $m; r mem-${m%.dll}-hd cityn1500ry $m; r mem-${m%.dll}-small cityn1500re $m; done; r mem-shadowoff cityn1500ry $N ACB_SHADOW
r pp-on cityn3000rtz b16.dll; r pp-street cityn3500r b16.dll
# q-*: 2560x1440 as the owner plays, Q against build11 of the day
for m in ${Q:-e12} ${P:-d12}; do for y in "" SHADE; do r1 q-$m$y cityn3500r $m.dll ${y:+ACB_$y}; r1 q-gpu-$m$y citywalk1500rg $m.dll ${y:+ACB_$y}; done; done; r1 q-watch-${Q:-e12} cityn900rf ${Q:-e12}.dll
# m-*: CPU time of the candidate layer by layer; i-*: a layer off must equal the module of the last build where nothing else changed, on twice must be equal
r m-on citywalk2400x $N; for y in STONE PLASTER HOLDS HOUSES PROPS HANGING SHADOW; do r m-$y citywalk2400x $N ACB_$y; done; r m-all citywalk2400x $N ACB_STONE-ACB_PLASTER-ACB_HOLDS-ACB_HOUSES-ACB_PROPS-ACB_HANGING-ACB_SHADOW; r m-none citywalk2400x none; r m-on2 citywalk2400x $N
r i-none cityn300 none; r i-alloff cityn300 $N ACB_STONE-ACB_PLASTER-ACB_HOLDS-ACB_HOUSES-ACB_PROPS-ACB_HANGING-ACB_SHADOW
# k-*: a cornice of the game from four metres
r k-on citylip ${LIP:-$N}; r k-off citylip ${LIP:-$N} ACB_STONE
[[ $# == 0 ]] || { k=(); for x in "${j[@]}"; do for p in "$@"; do [[ ${x#* } != "$p"* ]] || k+=("$x"); done; done; j=("${k[@]}"); }
exec flock bench.lock bash bench.sh "${j[@]}"
