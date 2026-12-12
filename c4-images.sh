# c4-images.sh c4ix|c4ix64 -- btop's part of c4's build-images.sh (c4ix) and of
# c4pc's src/c4pc/disk64.sh (c4ix64), which source it from c4's root
# (ports/README.md in c4). btop linked against C4IX's libc as c4ix-btop.c4r,
# which c4ix.vfs.txt names /bin/btop. Only C4IX has it: the bare machine and
# C4DOS have no terminal for it.
case "$1" in
c4ix)
    # make's objects (c4.mk), and the libc kept from the last time C4IX was built
    rm -f $DISK/c4ix-btop.c4r
    if [ -f .btop/btop.c4o ] && [ -f $PB/lib/libc.c4s ]; then
        say "linking btop for C4IX"
        ./c4rlink32 .btop/*.c4o -l $PB/lib/libc.c4s -o $DISK/c4ix-btop.c4r > /dev/null
    fi ;;
c4ix64)
    # the 64-bit disk compiles everything again, with lc64 ($LC), JOBS at once
    # (disk64.sh's par): the units, and the two made from btop's own files
    say "btop, at 64 bits"
    mkdir -p .btop
    python3 -I ports/btop/c4/tools/gen_wcwidth.py ports/btop/include/widechar_width.hpp .btop/wcwidth.c
    python3 -I ports/btop/c4/tools/gen_menu_tables.py ports/btop/src/btop_menu.cpp .btop/menu_tables.c
    par "-conforming -fno-builtin -c -D __C4IX__=1 -I src/c4ix/libc/include -I ports/btop/c4/src" btop_ ports/btop/c4/src \
        bt_rt btop_tools btop_theme btop_config btop_log btop_draw btop_shared btop_input btop_menu btop btop_collect_c4ix
    par "-conforming -fno-builtin -c -D __C4IX__=1 -I src/c4ix/libc/include -I ports/btop/c4/src" btop_ .btop wcwidth menu_tables
    $LINK $T/btop_*.c4o -l $T/lib/libc.c4s -o "$OUT/c4ix-btop.c4r" > /dev/null ;;
esac
