#!/bin/sh
# c4ix-trace.sh C4 FIXTURE -- B1's harness, 32 bits, under C4IX with
# B1_TRACE=1: where a run stops (c4ix.sh's run32 directory, made first).
set -e
C4=$(realpath $1)
FIXN=$2
D=$(realpath .c4btop/b1/run32)
C=c4
FLAGS="-O -conforming -fno-builtin -c -I $C4/src/c4ix/libc/include -I $C/src"
LC="$C4/c4sc-host32 -c 400000 compile"
mkdir -p $D/o
for u in bt_rt btop_tools btop_theme btop_config btop_log btop_draw btop_shared; do $LC $FLAGS $C/src/$u.c $D/o/$u.c4o > /dev/null; done
$LC $FLAGS .c4btop/b1/wcwidth.c $D/o/wcwidth.c4o > /dev/null
$LC $FLAGS $C/tests/b1/b1_c.c $D/o/b1_c.c4o > /dev/null
$C4/c4rlink32 $D/o/*.c4o -l $C4/src/c4bb/images/build/lib/libc.c4s -o $D/b1.c4r > /dev/null
rm -rf $D/o
( cd $D && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
printf 'B1_TRACE=1 b1 /b1/themes /b1/fix/%s.fix > /tmp/out.txt\nls -l /tmp/out.txt\nexit\n' $FIXN > $D/in-trace.txt
( cd $D && timeout 1800 $C4/c4m32 $C4/load-c4r.c -- $C4/src/c4bb/images/c4ix32.c4r < in-trace.txt > trace.txt 2>&1 ) || true
grep -a "trace\|out.txt\|c4ix:\|fault\|error" $D/trace.txt | tail -30
