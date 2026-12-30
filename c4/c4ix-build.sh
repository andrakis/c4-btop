#!/bin/sh
# c4ix-build.sh C4 BITS OUT -- btop for C4IX: every unit compiled by c4lc
# against C4IX's libc (32 or 64 bits) and linked with it into OUT/btop.c4r.
# BITS lp64: 64 bits, LP64 (c4lc -mlp64, the LP64 libc: c4's plan-lp64).
# C4 is a built c4 tree (its compilers and libc archives; nothing in it is
# written). From the fork's root. wcwidth.c and menu_tables.c are made from
# btop's own files first (c4/tools).
set -e
C4=$(realpath $1)
BITS=$2
OUT=$3
C=c4
UNITS="bt_rt btop_tools btop_theme btop_config btop_log btop_draw btop_shared btop_input btop_menu btop btop_collect_c4ix btop_collect_hv"
mkdir -p $OUT/o
python3 -I $C/tools/gen_wcwidth.py include/widechar_width.hpp $OUT/wcwidth.c
python3 -I $C/tools/gen_menu_tables.py src/btop_menu.cpp $OUT/menu_tables.c
M=
if [ $BITS = 64 ] || [ $BITS = lp64 ]; then LC="$C4/c4sc-host -c 400000 compile"; LINK=$C4/c4rlink; LIBC=$C4/.c4pc/d64/lib/libc.c4s
	[ $BITS = lp64 ] && { M=-mlp64; LIBC=$C4/.c4pc/d64/lib/lp64/libc.c4s; }
else LC="$C4/c4sc-host32 -c 400000 compile"; LINK=$C4/c4rlink32; LIBC=$C4/src/c4bb/images/build/lib/libc.c4s; fi
FLAGS="$M -O -conforming -fno-builtin -c -D __C4IX__=1 -I $C4/src/c4ix/libc/include -I $C/src"
for u in $UNITS; do
	$LC $FLAGS $C/src/$u.c $OUT/o/$u.c4o > $OUT/o/$u.log 2>&1 || { echo "$u:"; cat $OUT/o/$u.log; exit 1; }
done
for g in wcwidth menu_tables; do
	$LC $FLAGS $OUT/$g.c $OUT/o/$g.c4o > $OUT/o/$g.log 2>&1 || { echo "$g:"; cat $OUT/o/$g.log; exit 1; }
done
$LINK $OUT/o/*.c4o -l $LIBC -o $OUT/btop.c4r > $OUT/o/link.log 2>&1 || { cat $OUT/o/link.log; exit 1; }
rm -f $OUT/o/*.pp.c
echo "built $OUT/btop.c4r ($(wc -c < $OUT/btop.c4r) bytes)"
