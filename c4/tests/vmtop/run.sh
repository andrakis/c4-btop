#!/bin/sh
# run.sh C4 BITS -- vmtop against its fixture (mkfix.py), under C4IX on c4m
# (64) or c4m32 (32), with no terminal (BTOP_NOTTY), at a fixed size and
# clock: the fork's btop (c4ix-build.sh C4 BITS .c4btop/ixBITS first; BITS 32,
# 64 or lp64), run as
# vmtop, btop --vm and plain btop, with keys choosing each machine. From the
# fork's root. Frames in .c4btop/ixBITS/vmtop/*.txt.
set -u
C4=$(realpath $1)
BITS=$2
B=$(realpath .c4btop/ix$BITS)
D=$B/vmtop
rm -rf $D; mkdir -p $D/themes
if [ $BITS = 64 ] || [ $BITS = lp64 ]; then L=$C4/.c4pc/d64/lib; M=$C4/c4m; K=$C4/c4ix.c4r; cp $C4/c4ix-sh.c4r $D/
	$C4/c4sc-host -c 400000 compile -O -c -I $C4/src/c4ix/include $C4/src/c4ix/user/vfsload.c $D/vfsload.c4o > /dev/null
	$C4/c4rlink $D/vfsload.c4o $C4/libc4ix.c4l -o $D/c4ix-vfsload.c4r > /dev/null; rm -f $D/vfsload.c4o $D/vfsload.pp.c
else L=$C4/src/c4bb/images/build/lib; M=$C4/c4m32; K=$C4/src/c4bb/images/c4ix32.c4r
	cp $C4/src/c4bb/images/disk/c4ix-sh.c4r $C4/src/c4bb/images/disk/c4ix-vfsload.c4r $D/; fi
cp $L/libc.c4s $L/libc4ix.c4s $D/
# an LP64 program's libraries, which the loader maps for it (c4's disk64.sh)
[ $BITS = lp64 ] && { mkdir -p $D/lp64; cp $L/lp64/libc.c4s $L/lp64/libc4ix.c4s $D/lp64/; }
cp $B/btop.c4r $D/
cp themes/*.theme $D/themes/
python3 -I c4/tests/vmtop/mkfix.py $D/fix
printf '>\n' > $D/k1.txt
printf '>\n>\n' > $D/k2.txt
printf '>\n>\n>\n' > $D/k3.txt
printf '<\n' > $D/kback.txt
printf '>\ndown\ndown\ndown\nenter\n' > $D/kdet.txt
{
	echo "/: root"
	printf '\tbin/:\n\t\tbtop: btop.c4r\n\t\tvmtop: btop.c4r\n'
	printf '\tlib/:\n\t\tlibc.c4s: libc.c4s\n\t\tlibc4ix.c4s: libc4ix.c4s\n'
	[ $BITS = lp64 ] && printf '\t\tlp64/:\n\t\t\tlibc.c4s: lp64/libc.c4s\n\t\t\tlibc4ix.c4s: lp64/libc4ix.c4s\n'
	printf '\tusr/:\n\t\tshare/:\n\t\t\tbtop/:\n\t\t\t\tthemes/:\n'
	for t in $D/themes/*.theme; do n=$(basename $t); printf '\t\t\t\t\t%s: themes/%s\n' "$n" "$n"; done
	printf '\ttmp/:\n'
	for k in k1 k2 k3 kback kdet; do printf '\t\t%s.txt: %s.txt\n' $k $k; done
	printf '\t\tfix/:\n'
	for u in $(ls $D/fix); do
		printf '\t\t\t%s/:\n' $u
		for f in $(ls $D/fix/$u); do printf '\t\t\t\t%s: fix/%s/%s\n' $f $u $f; done
	done
} > $D/c4ix.vfs.txt
( cd $D && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
E="HOME=/tmp BTOP_NOTTY=1 BTOP_SIZE=40x150 BTOP_TIME=1765000000 BTOP_FRAMES=6"
F="VMTOP_FIXTURE=/tmp/fix"
{
	printf 'echo @@@ vm\n%s %s vmtop < /dev/null\n' "$E" "$F"
	printf 'echo @@@ dashvm\n%s %s btop --vm < /dev/null\n' "$E" "$F"
	printf 'echo @@@ guest\n%s %s BTOP_KEYS=/tmp/k1.txt vmtop < /dev/null\n' "$E" "$F"
	printf 'echo @@@ paused\n%s %s BTOP_KEYS=/tmp/k2.txt vmtop < /dev/null\n' "$E" "$F"
	printf 'echo @@@ noreport\n%s %s BTOP_KEYS=/tmp/k3.txt vmtop < /dev/null\n' "$E" "$F"
	printf 'echo @@@ back\n%s %s BTOP_KEYS=/tmp/kback.txt vmtop < /dev/null\n' "$E" "$F"
	printf 'echo @@@ detail\n%s %s BTOP_KEYS=/tmp/kdet.txt vmtop < /dev/null\n' "$E" "$F"
	printf 'echo @@@ tty\n%s %s BTOP_KEYS=/tmp/k1.txt vmtop -t < /dev/null\n' "$E" "$F"
	printf 'echo @@@ btop\n%s btop < /dev/null\n' "$E"
	printf 'echo @@@ nohv\n%s vmtop < /dev/null\necho rc=$?\n' "$E"
	printf 'echo @@@ end\nexit\n'
} > $D/in.txt
( cd $D && timeout 1800 script -q -f -e -c "$M $C4/load-c4r.c -- $K < in.txt" raw.txt > /dev/null 2> err.txt ) || true
python3 -I - $D/raw.txt $D <<'PY'
import re, sys
raw = open(sys.argv[1], 'rb').read()
parts = re.split(rb'@@@ (\w+)\r?\n', raw)
for i in range(1, len(parts) - 1, 2):
    open(sys.argv[2] + '/' + parts[i].decode() + '.txt', 'wb').write(parts[i + 1])
PY
fail=0
check() {  # NAME FILE PATTERN [absent]
	if [ ! -f "$D/$2.txt" ]; then echo "  FAIL  $1 (no output for $2)"; fail=1; return; fi
	if grep -aq -- "$3" "$D/$2.txt"; then r=1; else r=0; fi
	if [ "${4:-}" = absent ]; then r=$((1 - r)); fi
	if [ $r = 1 ]; then echo "  ok    $1"; else echo "  FAIL  $1"; fail=1; fi
}
ESC=$(printf '\033')
check "vm: the machines box"              vm      "machines"
check "vm: the cpu box is c4pc's"         vm      "c4pc: "
check "vm: VM 0 in the list"              vm      "control"
check "vm: a running guest"               vm      "build2"
check "vm: a paused one"                  vm      "paused"
check "vm: a stopped one"                 vm      "stopped"
check "vm: its address"                   vm      "10.4.0.2"
check "vm: VM 0's tasks shown"            vm      "tasks of control"
check "vm: vmtop itself among them"       vm      "vmtop\|btop"
check "vm: the proc box"                  vm      "proc"
check "vm: net by the hypervisor's clock" guest   "PiB/s" absent
check "vm: a card's bytes a second"       guest   "58.5 KiB/s"
check "vm: c4pc's memory"                 vm      "8.00 GiB"
check "btop --vm: the machines box"       dashvm  "machines"
check "guest: its tasks"                  guest   "tasks of build2"
check "guest: its spin"                   guest   "spin 100000"
check "guest: its spin's share (95% of 1 of 2)" guest "47.5"
check "guest: its sshd"                   guest   "sshd -F"
check "guest: a user by number"           guest   "1000"
check "guest: escapes shown as ?"         guest   "?]0;pwn?"
check "guest: no escape of the guest's"   guest   "${ESC}]0;pwn" absent
check "guest: no clear of the guest's"    guest   "evil ${ESC}\[2J" absent
check "paused: its tasks then, aging"     paused  "when paused, [4-9][0-9]s ago"
check "linux: does not report"            noreport "linux does not report its tasks"
check "<: back to the last made"          back    "old does not report its tasks"
check "detail: a guest task's view"       detail  "Status:"
check "detail: Elapsed"                   detail  "Elapsed:"
check "tty: the machines box"             tty     "machines"
check "tty: no braille"                   tty     "⣿\|⣀\|⡀\|⢀" absent
check "btop: no machines box"             btop    "machines" absent
check "btop: its own CPU"                 btop    "c4m"
check "no hypervisor: says so"            nohv    "not VM 0\|root's"
[ $fail = 0 ] && echo "vmtop fixture test ($BITS bits): OK" || { echo "vmtop fixture test ($BITS bits): FAILED (frames in $D)"; exit 1; }
