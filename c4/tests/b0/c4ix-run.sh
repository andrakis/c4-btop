#!/bin/sh
# c4ix-run.sh C4 [OUT] -- run c4ix.sh's b0 programs under C4IX on c4m (64
# bits) and c4m32 (32 bits), from a manifest naming the program, its libc,
# the themes and the sample config, and compare each output with upstream's
# (run.sh's cxx.txt). C4 is a built c4 tree; nothing in it is written.
set -e
C4=$(realpath $1)
OUT=$(realpath ${2:-.c4btop/b0})
FORK=$(pwd)
for bits in 64 32; do
	D=$OUT/run$bits
	rm -rf $D; mkdir -p $D/themes
	# the kernel, its shell (which init runs from where c4m started) and
	# the shared libraries, of the size wanted
	# and vfsload, which makes the files the manifest names (64 bits: built
	# here from the tree's source, as its Makefile's c4ix-%.c4r rule does)
	if [ $bits = 64 ]; then L=$C4/.c4pc/d64/lib; M=$C4/c4m; K=$C4/c4ix.c4r; cp $C4/c4ix-sh.c4r $D/
		$C4/c4sc-host -c 400000 compile -O -c -I $C4/src/c4ix/include $C4/src/c4ix/user/vfsload.c $D/vfsload.c4o > /dev/null
		$C4/c4rlink $D/vfsload.c4o $C4/libc4ix.c4l -o $D/c4ix-vfsload.c4r > /dev/null; rm -f $D/vfsload.c4o $D/vfsload.pp.c
	else L=$C4/src/c4bb/images/build/lib; M=$C4/c4m32; K=$C4/src/c4bb/images/c4ix32.c4r
		cp $C4/src/c4bb/images/disk/c4ix-sh.c4r $C4/src/c4bb/images/disk/c4ix-vfsload.c4r $D/; fi
	cp $L/libc.c4s $L/libc4ix.c4s $D/
	cp $OUT/b0_ix$bits.c4r $D/b0.c4r
	cp $FORK/c4/tests/b0/sample.conf $D/d.conf
	cp $FORK/themes/*.theme $D/themes/
	{
		echo "/: root"
		printf '\tbin/:\n\t\tb0: b0.c4r\n'
		printf '\tlib/:\n\t\tlibc.c4s: libc.c4s\n\t\tlibc4ix.c4s: libc4ix.c4s\n'
		printf '\tb0/:\n\t\td.conf: d.conf\n\t\tthemes/:\n'
		for t in $D/themes/*.theme; do n=$(basename $t); printf '\t\t\t%s: themes/%s\n' "$n" "$n"; done
	} > $D/c4ix.vfs.txt
	# the host files' sizes, which vfsload needs for any file bigger than
	# what it reads whole
	( cd $D && find . -type f ! -name c4ix.sizes -printf '%s %P\n' > c4ix.sizes )
	printf 'b0 /b0/themes /b0/d.conf\nexit\n' > $D/in.txt
	( cd $D && timeout 1800 $M $C4/load-c4r.c -- $K < in.txt > raw.txt 2> err.txt ) || true
	# the program's lines: after the shell's first prompt, up to the end
	# of the final config (its last option's line)
	python3 -I - $D/raw.txt $D/ix.txt <<'EOF'
import sys
raw = open(sys.argv[1], 'rb').read().replace(b'\r\n', b'\n')
p = b'c4ix@c4ix:/$'
i = raw.find(p)
out = raw[i + len(p):] if i >= 0 else raw
if out.startswith(b' '): out = out[1:]
if out.startswith(b'\n'): out = out[1:]
j = out.rfind(b'== final config\n')
if j >= 0:
    end = out.find(b'save_config_on_exit = ', j)
    out = out[:out.find(b'\n', end) + 1]
open(sys.argv[2], 'wb').write(out)
EOF
	if cmp -s $OUT/cxx.txt $D/ix.txt; then echo "B0 on C4IX ($bits bits): the C translation prints what btop's C++ prints"
	else echo "B0 on C4IX ($bits bits): DIFFERS"; diff $OUT/cxx.txt $D/ix.txt | head -20; fi
done
