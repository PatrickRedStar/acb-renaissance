#!/usr/bin/env bash
# Synthetic geometry, shader and installer tests. No game or capture.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d)
trap 'rm -rf -- "$T"' EXIT
export TMPDIR="$T" PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
for source in tests/gpu_clock.c tests/stream_clock.c tests/map_clock.c tests/motion_metric.c tests/pools.c tests/paving_state.c tests/test_road.c tests/unpack.c tests/test_road_fade.c tests/test_sweep.c tests/mesh.c tests/courses.c tests/rim.c tests/overhang.c tests/relief.c tests/tilt.c tests/budget.c tests/stencil_safe.c next/dressing/test_dressing.c next/props/test_props.c next/shadow/test_shadow.c; do
    echo "$source"
    clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror "$source" -lm -o "$T/check"
    "$T/check"
done
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-pointer-to-int-cast -Wno-void-pointer-to-int-cast -Wno-misleading-indentation -Wno-sign-compare next/props/test_draw.c -lm -o "$T/props"
ASAN_OPTIONS=detect_leaks=0 setarch -R "$T/props"      # its mesh table is keyed by mock addresses: random ones now and then fill a row and drop the ground
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function tests/clay.c -lm -o "$T/clay"
"$T/clay"
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function tests/layers.c -lm -o "$T/layers"
"$T/layers"
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function tests/moulding.c -lm -o "$T/moulding"
"$T/moulding"
clang -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all tests/test_trim_metric.c -o "$T/metric"
"$T/metric"
for name in house_window house_state holds_state; do
    clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function "tests/$name.c" -lm -o "$T/$name"
    "$T/$name"
done
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror next/banktext/test_banktext.c -lm -o "$T/banktext"
"$T/banktext"
"$T/banktext" 0
"$T/banktext" 2
python3 -IB tools/course_cross.py
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function tests/cornice_slice.c -lm -o "$T/cornice_lip"
"$T/cornice_lip" --synthetic "$T/section-lip.csv"
python3 -IB tools/cornice_view.py "$T/section-lip.csv" "$T/cornice.html"
node tests/check_cornice_view.cjs "$T/cornice.html"
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function tests/cornice_lip.c -lm -o "$T/lip-control"
"$T/lip-control"
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function -Inext/dressing tests/rosette.c -lm -o "$T/rosette"
"$T/rosette"
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror tests/eaves_section.c -lm -o "$T/eaves"
"$T/eaves" --synthetic "$T/section.csv"
python3 -B tools/eaves_section.py "$T/section.csv"
python3 -B next/light/test_light.py
python3 -B next/grade/test_grade.py
python3 -B next/shade/test_shade.py
python3 -B next/pots/test_pots.py
python3 -B next/vitals/test_vitals.py
python3 -B next/vitals/test_tables.py
python3 -B next/vitals/test_shared.py
python3 -IB next/tail/test_tail.py
python3 -IB next/lod/test_lod.py
python3 -IB next/hay/test_hay.py
python3 -IB next/mend/test_mend.py
python3 -B next/sky/test_sky.py
python3 -B next/loops/test_loops.py
python3 -B next/veil/test_veil.py
python3 -B next/spill/test_spill.py
python3 -B next/mirror/test_mirror.py
python3 -B next/reach/test_reach.py
python3 -B next/horizon/test_horizon.py
python3 -B tests/test_flame.py
python3 -B tests/test_redraw.py
python3 -B tests/waft_edge.py
python3 -B tests/test_edge_summary.py
python3 -B tests/point_energy.py > "$T/point-energy.json"
python3 -B tests/test_point_summary.py
python3 -B tests/test_point_release.py
python3 -B tests/waft_swap.py > "$T/energy.json"
if [[ -f tests/test_package.py ]]; then python3 -B tests/test_package.py; fi
python3 -B tests/test_evidence.py
python3 -B tests/test_episodes.py
python3 -B tests/test_materials.py
python3 -B tests/test_pair_index.py
python3 -B tests/test_signals.py
python3 -B tests/test_shadow_guard.py
python3 -B next/shadow/test_cell.py
python3 -B tests/test_material_queue.py
python3 -B tests/test_architecture_queue.py
python3 -B tests/test_material_batch.py
python3 -B tests/test_atlas.py
python3 -B tests/test_atlas_mix.py
python3 -B tests/test_metal.py
python3 -B tests/test_zinc_calls.py
python3 -B tests/test_zinc.py
python3 -B tests/test_trim_calls.py
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -O1 tests/zinc.cpp -o "$T/zinc"
"$T/zinc"
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -O1 tests/cliff.cpp -o "$T/cliff"
"$T/cliff"
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -O1 tests/atlas.cpp -o "$T/atlas"
"$T/atlas"
python3 -B tests/test_contour_batch.py
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -O1 tests/contour.cpp -o "$T/contour"
"$T/contour"
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -O1 tests/prefilter.cpp -o "$T/filter"
"$T/filter" "$T/normals.tex"
python3 -B tests/test_check_material_pack.py
python3 -B tests/test_pack_lab.py
python3 -B tests/test_pack_matrix.py
python3 -B tests/test_mix_summary.py
python3 -B tests/test_mix_matrix.py
python3 -B tests/test_mix_judge.py
python3 -B tests/test_mix_light.py
python3 -B tests/test_tone_detail.py
python3 -B tests/test_tone_light.py
python3 -B tests/test_tone_selection.py
python3 -B tests/test_tone_study.py
python3 -IB tests/profile_evidence.py --self-test
python3 -B tests/test_mix_view.py
python3 -B tests/test_panel_mips.py
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -O1 tests/parent_filter.cpp -o "$T/parent-filter"
"$T/parent-filter" "$T/coarse.tex"
python3 -B tests/test_motion_summary.py
python3 -B tests/test_mip_retention.py
python3 -B tests/test_select_mips.py
python3 -B tests/test_motion_view.py
python3 -B tests/test_overlay_proxy.py
python3 -B tests/test_overlay_trial.py
python3 -B tests/test_baseline.py
python3 -B tests/test_selector.py
python3 -B tests/test_compare_frames.py
python3 -B tests/test_gap_report.py
python3 -B tests/test_mesh_times.py
python3 -B tests/test_mesh_archive.py
python3 -B tests/test_map_times.py
python3 -BS tests/test_map_archive.py
python3 -B tests/test_stream_times.py
python3 -B tests/test_series_summary.py
python3 -B tests/test_series_compare.py
python3 -B tests/test_adjacent_stage.py
python3 -B tests/test_botany_summary.py
python3 -IB tests/test_pebble_summary.py
python3 -IB tests/test_spikes_summary.py
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Inext/dressing tests/pebble_cpu.c -lm -o "$T/pebble"
"$T/pebble" --write "$T/pebble.bin"
"$T/pebble" --compare "$T/pebble.bin"
python3 -BS tests/test_stream_archive.py
python3 -B tests/test_architecture_extra.py
python3 -B tests/test_paving.py
python3 -IB tests/film_state.py
python3 -IB tests/test_pool_rim.py
python3 -B tests/test_activation.py
python3 -B tests/test_map_isolation.py
python3 -B tests/test_program_table.py
python3 -B tests/test_relief_depth.py
python3 -B tests/test_lab_suite.py
clang -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -Wno-unused-parameter -Wno-unused-but-set-variable -Wno-unused-const-variable -Wno-misleading-indentation tests/plaster_state.c -lm -o "$T/plaster"
ASAN_OPTIONS=detect_leaks=0 "$T/plaster"
python3 -B tests/test_plaster.py
python3 -B tests/test_holds.py
bash tests/install.sh
echo 'CPU suite OK'
