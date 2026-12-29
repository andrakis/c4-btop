#!/bin/sh
# test-btop.sh -- make test-btop (c4.mk): btop on C4IX, as c4's images have it
# (/bin/btop, c4-images.sh), under C4IX on c4m32, drawing with no terminal
# (BTOP_NOTTY) at a fixed size and clock, three updates, from c4's root:
#   - the four boxes and their titles, C4IX's CPU name, btop itself in the
#     process list, 24-bit colours and braille graphs;
#   - -l: 256 colours only (38;5;, no 38;2;);
#   - -t: tty mode (no braille, the TTY theme's 16 colours);
#   - keys (BTOP_KEYS): down, enter -- the detailed view of a process, its
#     Status and Elapsed labels.
# The frames are in .btop/test/*.txt.
#
# test-btop.sh c4pc64 (make test-btop BTOP_TEST=c4pc64): the same on the
# 64-bit system, the 64-bit disk's /bin/btop (ILP64, or LP64 when the disk
# was made with PORTS_LP64=1: plan-lp64 L8a), booted on c4pc-host64w with
# the MMU, the commands its console's input (c4's make c4pc-host64w
# .c4pc/disk64.tar first). Its frames are in .btop/test64.
set -u
IMAGES=${IMAGES:-src/c4bb/images}
DISK=$IMAGES/disk
W=$(pwd)/.btop/test
E="HOME=/tmp BTOP_NOTTY=1 BTOP_SIZE=40x120 BTOP_TIME=1765000000 BTOP_FRAMES=3"
CPUNAME=c4m
if [ "${1:-}" = c4pc64 ]; then
	W=$(pwd)/.btop/test64 D64=.c4pc/disk64
	for f in c4pc-host64w $D64/c4ix.c4r $D64/c4ix.vfs.txt; do
		[ -f $f ] || { echo "test-btop: $f is not built (make c4pc-host64w .c4pc/disk64.tar)"; exit 1; }
	done
	if [ ! -f $D64/c4ix-btop.c4r ]; then echo "  skip  test-btop c4pc64 (the 64-bit disk has no btop)"; exit 0; fi
	rm -rf $W; mkdir -p $W
	echo "test-btop: c4pc64, the 64-bit disk's btop"
	{
		printf 'echo down > /tmp/keys.txt\necho down >> /tmp/keys.txt\necho enter >> /tmp/keys.txt\n'
		printf 'echo @@@ plain\n%s btop\n' "$E"
		printf 'echo @@@ low\n%s btop -l\n' "$E"
		printf 'echo @@@ tty\n%s btop -t\n' "$E"
		printf 'echo @@@ keys\n%s BTOP_KEYS=/tmp/keys.txt btop\n' "$E"
		printf 'echo @@@ end\nshutdown\n'
	} > $W/in.txt
	timeout 1800 ./c4pc-host64w -s --mmu -hz 200 -m 128 -d $D64 $D64/c4ix.c4r < $W/in.txt > $W/raw.txt 2> $W/err.txt || true
	CPUNAME=
else
for f in c4m32 load-c4r.c $IMAGES/c4ix32.c4r $DISK/c4ix-sh.c4r $DISK/c4ix-vfsload.c4r $IMAGES/build/lib/libc.c4s; do
	[ -f $f ] || { echo "test-btop: $f is not built (make c4bb-images)"; exit 1; }
done
if [ ! -f $DISK/c4ix-btop.c4r ]; then echo "  skip  test-btop (no ports/btop: git submodule update --init ports/btop)"; exit 0; fi
rm -rf $W; mkdir -p $W/themes
cp $DISK/c4ix-sh.c4r $DISK/c4ix-vfsload.c4r $W/
cp $IMAGES/build/lib/libc.c4s $IMAGES/build/lib/libc4ix.c4s $W/
cp $DISK/c4ix-btop.c4r $W/btop.c4r
cp ports/btop/themes/*.theme $W/themes/
{
	echo "/: root"
	printf '\tbin/:\n\t\tbtop: btop.c4r\n'
	printf '\tlib/:\n\t\tlibc.c4s: libc.c4s\n\t\tlibc4ix.c4s: libc4ix.c4s\n'
	printf '\tusr/:\n\t\tshare/:\n\t\t\tbtop/:\n\t\t\t\tthemes/:\n'
	for t in $W/themes/*.theme; do n=$(basename $t); printf '\t\t\t\t\t%s: themes/%s\n' "$n" "$n"; done
	printf '\ttmp/:\n'
} > $W/c4ix.vfs.txt
printf 'down\ndown\nenter\n' > $W/keys.txt
( cd $W && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
{
	printf 'echo @@@ plain\n%s btop\n' "$E"
	printf 'echo @@@ low\n%s btop -l\n' "$E"
	printf 'echo @@@ tty\n%s btop -t\n' "$E"
	printf 'echo @@@ keys\n%s BTOP_KEYS=/tmp/keys.txt btop\n' "$E"
	printf 'echo @@@ end\nexit\n'
} > $W/in.txt
sed -i 's|^\ttmp/:$|\ttmp/:\n\t\tkeys.txt: keys.txt|' $W/c4ix.vfs.txt
( cd $W && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
R=$(pwd)
# under script(1), so what C4IX wrote is kept if c4m32 itself falls over
# (stdbuf cannot: its library is 64-bit, c4m32 is not)
( cd $W && timeout 3600 script -q -f -e -c "$R/c4m32 $R/load-c4r.c -- $R/$IMAGES/c4ix32.c4r < in.txt" raw.txt > /dev/null 2> err.txt ) || true
fi
python3 -I - $W/raw.txt $W <<'EOF'
import re, sys
raw = open(sys.argv[1], 'rb').read()
parts = re.split(rb'@@@ (\w+)\r?\n', raw)
for i in range(1, len(parts) - 1, 2):
    open(sys.argv[2] + '/' + parts[i].decode() + '.txt', 'wb').write(parts[i + 1])
EOF
fail=0
check() {  # NAME FILE PATTERN [absent]
	if [ ! -f "$W/$2.txt" ]; then echo "  FAIL  $1 (no output for $2)"; fail=1; return; fi
	if grep -aq -- "$3" "$W/$2.txt"; then r=1; else r=0; fi
	if [ "${4:-}" = absent ]; then r=$((1 - r)); fi
	if [ $r = 1 ]; then echo "  ok    $1"; else echo "  FAIL  $1"; fail=1; fi
}
check "the cpu box"               plain "cpu"
check "the mem box"               plain "mem"
check "the net box"               plain "net"
check "the proc box"              plain "proc"
[ -n "$CPUNAME" ] && check "C4IX's CPU name"           plain "$CPUNAME"
check "btop in the process list"  plain "btop"
check "24-bit colours"            plain "38;2;"
check "braille graphs"            plain "⣿\|⣀\|⡀\|⢀"
check "-l: 256 colours"           low   "38;5;"
check "-l: no 24-bit colours"     low   "38;2;" absent
check "-t: no braille"            tty   "⣿\|⣀\|⡀\|⢀" absent
check "-t: the TTY theme"         tty   "\[0;40m"
check "keys: the detailed view"   keys  "Status:"
check "keys: Elapsed"             keys  "Elapsed:"
[ $fail = 0 ] && echo "test-btop: OK" || { echo "test-btop: FAILED (frames in $W)"; exit 1; }
