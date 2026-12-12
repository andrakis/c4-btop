#!/bin/sh
# run.sh [OUT] -- B0's test: the C translation of btop_tools, btop_theme and
# btop_config, built by gcc (32 and 64 bits), against upstream btop's C++
# built by g++, on the same inputs (b0_cases.h, sample.conf, themes/).
# Run from the fork's root. Each line the two print must be the same.
set -e
OUT=${1:-.c4btop/b0}
C=c4
mkdir -p "$OUT"
python3 -I $C/tools/gen_wcwidth.py include/widechar_width.hpp "$OUT/wcwidth.c"
SRCS="$C/src/bt_rt.c $C/src/btop_tools.c $C/src/btop_theme.c $C/src/btop_config.c $C/src/btop_log.c $OUT/wcwidth.c"
gcc -m32 -O1 -w -I $C/src -o "$OUT/b0_c32" $C/tests/b0/b0_c.c $SRCS -lm
gcc -O1 -w -I $C/src -o "$OUT/b0_c64" $C/tests/b0/b0_c.c $SRCS -lm
g++ -std=c++23 -O1 -w -I src -I include -I $C/tests/b0 -DFMT_HEADER_ONLY -o "$OUT/b0_cxx" \
	$C/tests/b0/b0_cxx.cpp src/btop_tools.cpp src/btop_theme.cpp src/btop_config.cpp src/btop_log.cpp
cp $C/tests/b0/sample.conf "$OUT/a.conf"; cp $C/tests/b0/sample.conf "$OUT/b.conf"; cp $C/tests/b0/sample.conf "$OUT/c.conf"
"$OUT/b0_cxx" themes "$OUT/a.conf" > "$OUT/cxx.txt"
"$OUT/b0_c32" themes "$OUT/b.conf" > "$OUT/c32.txt"
"$OUT/b0_c64" themes "$OUT/c.conf" > "$OUT/c64.txt"
echo "lines: $(wc -l < "$OUT/cxx.txt")"
cmp "$OUT/cxx.txt" "$OUT/c32.txt" && cmp "$OUT/cxx.txt" "$OUT/c64.txt" && echo "B0: the C translation prints what btop's C++ prints"
