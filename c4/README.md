# c4-btop: btop translated to C for C4IX

This branch (`c4`) of [andrakis/c4-btop](https://github.com/andrakis/c4-btop), a fork of
[aristocratos/btop](https://github.com/aristocratos/btop), holds btop v1.4.8 translated by
hand from C++20 to C. The C is built by c4lc, C4's C compiler, against C4IX's libc, so btop
runs on C4IX (a c4pc machine, the Pi, or an ssh login into either).

Why a translation: btop's C++20 (templates, lambdas, ranges, `std::filesystem`, exceptions,
threads, fmt) is far beyond c4cxx, C4's C++ front end. The plan, with the measurements, is in
c4's `docs/` (and helios `~/gate/plans/plan-btop.md`).

## Layout

- `src/` -- the C. Each file translates the btop file it is named after, keeping btop's
  structure and names (`Namespace::name` becomes `namespace_name`):
  - `bt_rt.[ch]` -- new: the parts of the C++ library and fmt that btop uses.
  - `btop.h` -- btop's headers in one.
  - `btop_tools.c`, `btop_theme.c`, `btop_config.c`, `btop_log.c`, `btop_draw.c`, ...
- `tools/gen_wcwidth.py` -- makes `wcwidth.c` from btop's `include/widechar_width.hpp`.
- `tests/` -- each milestone's test: the C against upstream btop's own C++, on the same inputs.

## Tests

- `sh c4/tests/b0/run.sh` (from the fork's root): tools, themes and config, built by gcc at
  32 and 64 bits, against upstream's C++ built by g++ -- every line the same.
- `sh c4/tests/b0/c4ix.sh C4` then `sh c4/tests/b0/c4ix-run.sh C4`, with C4 a built c4 tree:
  the same, compiled by c4lc and run under C4IX on c4m (64 bits) and c4m32 (32 bits).
- c4's `make test-btop` (`tests/test-btop.sh`): `/bin/btop` of c4's 32-bit images under
  C4IX on c4m32, its frames checked; `make test-btop BTOP_TEST=c4pc64` the same for the
  64-bit disk's btop on c4pc-host64w, ILP64, or LP64 (c4lc `-mlp64`, against
  `/lib/lp64/libc.c4s`) when c4 made the disk with `PORTS_LP64=1` (plan-lp64 L8a).
  `src/btop_collect_c4ix.c`'s copies of the kernel's records (cpustat.h's, SYS_STATFS's,
  SYS_NETCTL's) are words, `long`, as the kernel writes them: with `int`s an LP64 btop's
  SYS_CPUSTAT overran them and it fell over after its first frame.

## Licence

btop is Apache-2.0 (`LICENSE`). The translation is a derivative work under the same licence;
`NOTICE` says what was changed.
