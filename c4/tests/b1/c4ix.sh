#!/bin/sh
# c4ix.sh C4 [OUT] -- B1 on C4IX: b1_c compiled by c4lc against C4IX's libc
# (64 and 32 bits), run under C4IX on c4m and c4m32 on a few fixtures, each
# frame's bytes compared with upstream's (run.sh's .cxx files, made first).
# C4 is a built c4 tree; nothing in it is written. From the fork's root.
set -e
C4=$(realpath $1)
OUT=$(realpath ${2:-.c4btop/b1})
FORK=$(pwd)
C=c4
FIX="default tty tree detailed keys resize c4ix"
FLAGS="-O -conforming -fno-builtin -c -I $C4/src/c4ix/libc/include -I $C/src"
UNITS="bt_rt btop_tools btop_theme btop_config btop_log btop_draw btop_shared"
fail=0
for bits in 64 32; do
	D=$OUT/run$bits
	rm -rf $D; mkdir -p $D/o $D/themes $D/fix
	if [ $bits = 64 ]; then LC="$C4/c4sc-host -c 400000 compile"; LINK=$C4/c4rlink; L=$C4/.c4pc/d64/lib; M=$C4/c4m; K=$C4/c4ix.c4r
		cp $C4/c4ix-sh.c4r $D/
		$LC -O -c -I $C4/src/c4ix/include $C4/src/c4ix/user/vfsload.c $D/o/vfsload.c4o > /dev/null
		$LINK $D/o/vfsload.c4o $C4/libc4ix.c4l -o $D/c4ix-vfsload.c4r > /dev/null
	else LC="$C4/c4sc-host32 -c 400000 compile"; LINK=$C4/c4rlink32; L=$C4/src/c4bb/images/build/lib; M=$C4/c4m32; K=$C4/src/c4bb/images/c4ix32.c4r
		cp $C4/src/c4bb/images/disk/c4ix-sh.c4r $C4/src/c4bb/images/disk/c4ix-vfsload.c4r $D/; fi
	for u in $UNITS; do $LC $FLAGS $C/src/$u.c $D/o/$u.c4o > $D/o/$u.log 2>&1 || { cat $D/o/$u.log; exit 1; }; done
	$LC $FLAGS $OUT/wcwidth.c $D/o/wcwidth.c4o > $D/o/wcwidth.log 2>&1 || { cat $D/o/wcwidth.log; exit 1; }
	$LC $FLAGS $C/tests/b1/b1_c.c $D/o/b1_c.c4o > $D/o/b1_c.log 2>&1 || { cat $D/o/b1_c.log; exit 1; }
	$LINK $D/o/*.c4o -l $L/libc.c4s -o $D/b1.c4r > $D/o/link.log 2>&1 || { cat $D/o/link.log; exit 1; }
	rm -rf $D/o
	cp $L/libc.c4s $L/libc4ix.c4s $D/
	cp $FORK/themes/*.theme $D/themes/
	for n in $FIX; do cp $OUT/fix/$n.fix $D/fix/; done
	{
		echo "/: root"
		printf '\tbin/:\n\t\tb1: b1.c4r\n'
		printf '\tlib/:\n\t\tlibc.c4s: libc.c4s\n\t\tlibc4ix.c4s: libc4ix.c4s\n'
		printf '\tb1/:\n\t\tthemes/:\n'
		for t in $D/themes/*.theme; do n=$(basename $t); printf '\t\t\t%s: themes/%s\n' "$n" "$n"; done
		printf '\t\tfix/:\n'
		for n in $FIX; do printf '\t\t\t%s.fix: fix/%s.fix\n' $n $n; done
	} > $D/c4ix.vfs.txt
	( cd $D && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
	: > $D/in.txt
	for n in $FIX; do printf 'echo @@@ %s\nb1 /b1/themes /b1/fix/%s.fix\n' $n $n >> $D/in.txt; done
	printf 'echo @@@ end\nexit\n' >> $D/in.txt
	( cd $D && timeout 3600 $M $C4/load-c4r.c -- $K < in.txt > raw.txt 2> err.txt ) || true
	# each fixture's frames: from the line after its marker to the next marker's prompt
	python3 -I - $D/raw.txt $D <<'EOF'
import re, sys
raw = open(sys.argv[1], 'rb').read().replace(b'\r\n', b'\n')
parts = re.split(rb'@@@ (\S+)\n', raw)
for i in range(1, len(parts) - 1, 2):
    name, body = parts[i].decode(), parts[i + 1]
    p = b'c4ix@c4ix:/$\n'
    if body.startswith(p): body = body[len(p):]
    j = body.rfind(b'c4ix@c4ix:/$')
    if j >= 0: body = body[:j]
    open(sys.argv[2] + '/' + name + '.ix', 'wb').write(body)
EOF
	for n in $FIX; do
		if [ -f $D/$n.ix ] && cmp -s $OUT/$n.cxx $D/$n.ix; then echo "B1 on C4IX ($bits bits) $n: same"
		else echo "B1 on C4IX ($bits bits) $n: DIFFERS"; fail=1; fi
	done
done
exit $fail
