# c4.mk -- btop's part of c4's Makefile. c4 includes it from ports/btop/c4.mk,
# its submodule, and runs it from c4's root, with c4's tools and variables
# (ports/README.md in c4). Without it, c4 builds everything else, and
# test-btop says it was skipped.

# btop is c4/src/*.c, btop v1.4.8 translated to C (c4/README.md), compiled by
# c4lc against C4IX's libc and linked with it by c4-images.sh: /bin/btop.
# wcwidth.c and menu_tables.c are made from btop's own widechar_width.hpp and
# btop_menu.cpp by the tools in c4/tools.
BTOP       := ports/btop
BTOP_UNITS := bt_rt btop_tools btop_theme btop_config btop_log btop_draw btop_shared btop_input btop_menu btop btop_collect_c4ix btop_collect_hv
BTOP_GEN   := wcwidth menu_tables
BTOP_HDRS  := $(wildcard $(BTOP)/c4/src/*.h) $(wildcard src/c4ix/libc/include/*.h src/c4ix/libc/include/sys/*.h)
BTOP_CC    := $(call lc32,-c 400000) -O $(IMG_G) -conforming -fno-builtin -c -D __C4IX__=1 -I src/c4ix/libc/include -I $(BTOP)/c4/src

.btop/wcwidth.c: $(BTOP)/include/widechar_width.hpp $(BTOP)/c4/tools/gen_wcwidth.py
	@mkdir -p .btop
	python3 -I $(BTOP)/c4/tools/gen_wcwidth.py $< $@
.btop/menu_tables.c: $(BTOP)/src/btop_menu.cpp $(BTOP)/c4/tools/gen_menu_tables.py
	@mkdir -p .btop
	python3 -I $(BTOP)/c4/tools/gen_menu_tables.py $< $@
.btop/%.c4o: $(BTOP)/c4/src/%.c $(BTOP_HDRS) $(C4LC_LISP) .img_g | $(LC32_BIN)
	@mkdir -p .btop
	$(BTOP_CC) $< $@ > /dev/null
	@rm -f .btop/$*.pp.c
.btop/%.c4o: .btop/%.c $(C4LC_LISP) .img_g | $(LC32_BIN)
	$(BTOP_CC) $< $@ > /dev/null
	@rm -f .btop/$*.pp.c
btop-objs: $(BTOP_UNITS:%=.btop/%.c4o) $(BTOP_GEN:%=.btop/%.c4o)
PORT_OBJS += btop-objs
PHONY += btop-objs

# c4pc's 64-bit disk (src/c4pc/disk64.sh) compiles the units again
.c4pc/disk64.tar: $(BTOP_UNITS:%=$(BTOP)/c4/src/%.c) $(wildcard $(BTOP)/c4/src/*.h) $(BTOP)/c4-images.sh

# test-btop: c4/tests/test-btop.sh (c4/tests/README.md). BTOP_TEST=c4pc64
# runs the 64-bit disk's btop instead (make c4pc-host64w .c4pc/disk64.tar
# first; LP64 when that was made with PORTS_LP64=1)
test-btop: btop-objs c4bb-images
	sh $(BTOP)/c4/tests/test-btop.sh $(BTOP_TEST)
PORT_TESTS += test-btop
PHONY += test-btop
