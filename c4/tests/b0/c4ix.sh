#!/bin/sh
# c4ix.sh C4 [OUT] -- B0's test on C4IX: the same b0_c.c compiled by c4lc
# against C4IX's libc (32 and 64 bits), run under C4IX on c4m, its output
# compared with upstream's (run.sh's cxx.txt, made first). C4 is a built c4
# tree (its compilers, libc archives and kernel are used, nothing written).
# Run from the fork's root.
set -e
C4=$1
OUT=$(realpath ${2:-.c4btop/b0})
C=c4
FLAGS="-O -conforming -fno-builtin -c -I $C4/src/c4ix/libc/include -I $C/src"
UNITS="bt_rt btop_tools btop_theme btop_config btop_log"
for bits in 64 32; do
	if [ $bits = 64 ]; then LC="$C4/c4sc-host -c 400000 compile"; LINK=$C4/c4rlink; LIBC=$C4/.c4pc/d64/lib/libc.c4s
	else LC="$C4/c4sc-host32 -c 400000 compile"; LINK=$C4/c4rlink32; LIBC=$C4/src/c4bb/images/build/lib/libc.c4s; fi
	mkdir -p $OUT/o$bits
	for u in $UNITS; do $LC $FLAGS $C/src/$u.c $OUT/o$bits/$u.c4o > $OUT/o$bits/$u.log 2>&1 || { cat $OUT/o$bits/$u.log; exit 1; }; done
	$LC $FLAGS $OUT/wcwidth.c $OUT/o$bits/wcwidth.c4o > $OUT/o$bits/wcwidth.log 2>&1 || { cat $OUT/o$bits/wcwidth.log; exit 1; }
	$LC $FLAGS $C/tests/b0/b0_c.c $OUT/o$bits/b0_c.c4o > $OUT/o$bits/b0_c.log 2>&1 || { cat $OUT/o$bits/b0_c.log; exit 1; }
	$LINK $OUT/o$bits/*.c4o -l $LIBC -o $OUT/b0_ix$bits.c4r > $OUT/o$bits/link.log 2>&1 || { cat $OUT/o$bits/link.log; exit 1; }
	echo "built $OUT/b0_ix$bits.c4r"
done
