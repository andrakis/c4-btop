#!/bin/sh
# c4ix-try.sh C4 BITS [FRAMES] [ROWSxCOLS] -- btop (c4ix-build.sh's) under
# C4IX on c4m, with no terminal (BTOP_NOTTY): FRAMES updates at a fixed size,
# drawn to the console, which is this script's output (OUT/raw.txt).
# Run from the fork's root after c4ix-build.sh C4 BITS .c4btop/ixBITS.
set -e
C4=$(realpath $1)
BITS=$2
FRAMES=${3:-2}
SIZE=${4:-40x120}
B=$(realpath .c4btop/ix$BITS)
D=$B/try
rm -rf $D; mkdir -p $D/themes
if [ $BITS = 64 ]; then L=$C4/.c4pc/d64/lib; M=$C4/c4m; K=$C4/c4ix.c4r; cp $C4/c4ix-sh.c4r $D/
	$C4/c4sc-host -c 400000 compile -O -c -I $C4/src/c4ix/include $C4/src/c4ix/user/vfsload.c $D/vfsload.c4o > /dev/null
	$C4/c4rlink $D/vfsload.c4o $C4/libc4ix.c4l -o $D/c4ix-vfsload.c4r > /dev/null; rm -f $D/vfsload.c4o $D/vfsload.pp.c
else L=$C4/src/c4bb/images/build/lib; M=$C4/c4m32; K=$C4/src/c4bb/images/c4ix32.c4r
	cp $C4/src/c4bb/images/disk/c4ix-sh.c4r $C4/src/c4bb/images/disk/c4ix-vfsload.c4r $D/; fi
cp $L/libc.c4s $L/libc4ix.c4s $D/
cp $B/btop.c4r $D/
cp themes/*.theme $D/themes/
{
	echo "/: root"
	printf '\tbin/:\n\t\tbtop: btop.c4r\n'
	printf '\tlib/:\n\t\tlibc.c4s: libc.c4s\n\t\tlibc4ix.c4s: libc4ix.c4s\n'
	printf '\tusr/:\n\t\tshare/:\n\t\t\tbtop/:\n\t\t\t\tthemes/:\n'
	for t in $D/themes/*.theme; do n=$(basename $t); printf '\t\t\t\t\t%s: themes/%s\n' "$n" "$n"; done
	printf '\ttmp/:\n'
} > $D/c4ix.vfs.txt
( cd $D && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
printf 'HOME=/tmp BTOP_TRACE=1 BTOP_NOTTY=1 BTOP_SIZE=%s BTOP_FRAMES=%s btop < /dev/null\necho rc=$?\nexit\n' $SIZE $FRAMES > $D/in.txt
# under script(1): c4m's output on a pty is written a line at a time, so what
# came before a crash of the host's c4m is still there
if [ "${HOST:-c4m}" = libjs ]; then
	# libjs's c4m (the page's, in node): the host whose heap /proc/meminfo
	# reads (plain c4m has none, and C4IX's /proc/meminfo crashes it)
	( cd $D && timeout 3600 script -q -f -e -c "node $C4/libjs/cli.js -m 512 -d . $K < in.txt" raw.txt > /dev/null 2> err.txt ) || true
else
	( cd $D && timeout 3600 script -q -f -e -c "$M $C4/load-c4r.c -- $K < in.txt" raw.txt > /dev/null 2> err.txt ) || true
fi
echo "raw output: $D/raw.txt ($(wc -c < $D/raw.txt) bytes)"
tail -c 300 $D/raw.txt | cat -v | tail -5
