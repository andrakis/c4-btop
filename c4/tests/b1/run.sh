#!/bin/sh
# run.sh [OUT] -- B1's test: btop_draw and btop_shared as translated (gcc, 32
# and 64 bits) against upstream btop's own btop_draw.cpp and btop_shared.cpp
# (g++, no GPU support, as the translation), fed the same fixtures (made by
# gen_fixtures.py). Every frame's bytes must be the same. From the fork's root.
set -e
OUT=${1:-.c4btop/b1}
C=c4
mkdir -p "$OUT/fix"
python3 -I $C/tests/b1/gen_fixtures.py "$OUT/fix"
python3 -I $C/tools/gen_wcwidth.py include/widechar_width.hpp "$OUT/wcwidth.c"
SRCS="$C/src/bt_rt.c $C/src/btop_tools.c $C/src/btop_theme.c $C/src/btop_config.c $C/src/btop_log.c $C/src/btop_draw.c $C/src/btop_shared.c $OUT/wcwidth.c"
gcc -m32 -O1 -w -I $C/src -o "$OUT/b1_c32" $C/tests/b1/b1_c.c $SRCS -lm
gcc -O1 -w -I $C/src -o "$OUT/b1_c64" $C/tests/b1/b1_c.c $SRCS -lm
g++ -std=c++23 -O1 -w -I src -I include -DFMT_HEADER_ONLY -o "$OUT/b1_cxx" \
	$C/tests/b1/b1_cxx.cpp src/btop_draw.cpp src/btop_shared.cpp src/btop_tools.cpp src/btop_theme.cpp src/btop_config.cpp src/btop_log.cpp
fail=0
for f in "$OUT"/fix/*.fix; do
	n=$(basename "$f" .fix)
	"$OUT/b1_cxx" themes "$f" > "$OUT/$n.cxx" 2> "$OUT/$n.cxx.err" || { echo "$n: upstream failed"; fail=1; continue; }
	"$OUT/b1_c32" themes "$f" > "$OUT/$n.c32" 2> "$OUT/$n.c32.err" || true
	"$OUT/b1_c64" themes "$f" > "$OUT/$n.c64" 2> "$OUT/$n.c64.err" || true
	if cmp -s "$OUT/$n.cxx" "$OUT/$n.c32" && cmp -s "$OUT/$n.cxx" "$OUT/$n.c64"; then
		echo "$n: same ($(wc -c < "$OUT/$n.cxx") bytes, $(grep -c '^=== frame' "$OUT/$n.cxx") frames)"
	else
		echo "$n: DIFFERS"; fail=1
	fi
done
[ $fail = 0 ] && echo "B1: every fixture's frames are upstream's, byte for byte"
exit $fail
