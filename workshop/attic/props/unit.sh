#!/usr/bin/env bash
# Both unit tests of the props layer. Run from the clone.
set -eu
O=${TMPDIR:-${ACB_TMP:-/tmp/acb-lab}}
F="-std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-pointer-to-int-cast -Wno-void-pointer-to-int-cast -Wno-misleading-indentation -Wno-sign-compare"
for n in test_props test_draw; do clang $F next/props/$n.c -lm -o $O/$n; ASAN_OPTIONS=detect_leaks=0 $O/$n || exit 1; done
