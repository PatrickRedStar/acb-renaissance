P=../../../next/props; F="-std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror"
clang $F $P/test_props.c -lm -o tp && ./tp | tail -9; clang $F -Wno-pointer-to-int-cast -Wno-void-pointer-to-int-cast -Wno-misleading-indentation -Wno-sign-compare $P/test_draw.c -lm -o td && ASAN_OPTIONS=detect_leaks=0 ./td
