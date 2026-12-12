/* b0_cases.h -- the inputs B0's test gives both builds: the C translation
   (b0_c.c) and upstream btop's own C++ (b0_cxx.cpp). Each prints the same
   lines; test-btop-b0 compares them. */
static const char *b0_strs[] = {
	"", "a", "hello world", "  two  spaces  ", "h\xc3\xa9llo", "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e",
	"mix \xe6\x97\xa5 x", "\xf0\x9f\x98\x80 smile", "bad \xff byte", "tab\there", "ctl\x01\x02x",
	"\xe2\x96\x88\xe2\x96\x88 blocks", "\xe2\xa3\xbf\xe2\xa1\x80 braille", "comb e\xcc\x81", 0
};
static const int b0_lens[] = { 0, 1, 2, 3, 5, 8, 12, 20, -1 };
static const unsigned long long b0_nums[] = {
	0ULL, 1ULL, 7ULL, 99ULL, 100ULL, 999ULL, 1000ULL, 1023ULL, 1024ULL, 1025ULL, 4095ULL, 10000ULL,
	102399ULL, 102400ULL, 1048575ULL, 1048576ULL, 123456789ULL, 999999999ULL, 1000000000ULL,
	17179869184ULL, 1099511627776ULL, 123456789012345ULL, 18000000000000000ULL, ~0ULL
};
static const unsigned long long b0_secs[] = { 0, 9, 59, 60, 61, 3599, 3600, 86399, 86400, 90061, 1000000, 31536000 };
static const char *b0_colored[] = {
	"\x1b[38;2;10;20;30mred\x1b[0m plain", "\x1b[1mbold\x1b[22m", "\x1b[38;5;123mx", "\x1b[1;2;3;4;5m4semis",
	"\x1b[1;23;3;4;5mbad", "\x1b[;1mnot", "\x1b[12;34f move", "\x1b[0;40mtty", 0
};
static const char *b0_hex[] = { "#00", "#cc", "#ff", "#b54040", "#000000", "#ffffff", "#12", "#zz", "#1234", "#", "", 0 };
static const char *b0_theme_names[] = {
	"main_bg", "main_fg", "title", "hi_fg", "selected_bg", "selected_fg", "inactive_fg", "graph_text",
	"meter_bg", "proc_misc", "cpu_box", "mem_box", "net_box", "proc_box", "div_line", "temp_start",
	"temp_mid", "temp_end", "cpu_start", "cpu_mid", "cpu_end", "free_start", "free_mid", "free_end",
	"cached_start", "cached_mid", "cached_end", "available_start", "available_mid", "available_end",
	"used_start", "used_mid", "used_end", "download_start", "download_mid", "download_end",
	"upload_start", "upload_mid", "upload_end", "process_start", "process_mid", "process_end",
	"proc_pause_bg", "proc_follow_bg", "proc_banner_bg", "proc_banner_fg", "followed_bg", "followed_fg", 0
};
static const char *b0_grads[] = {
	"temp", "cpu", "free", "cached", "available", "used", "download", "upload", "process", "proc", "proc_color", 0
};
static const char *b0_presets[] = {
	"", "cpu:0:default", "cpu:1:braille,mem:0:tty", "cpu:0:x", "foo:0:default", "cpu:2:default",
	"a b c d e f g h i j", "cpu:0:default,mem:0:default,net:0:default,proc:0:default,cpu:0:tty", 0
};
