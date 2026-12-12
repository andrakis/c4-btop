/* btop_tools.c -- btop's src/btop_tools.cpp and btop_tools.hpp in C.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   Left out: DebugTimer and the atomic locks (one thread here; see btop.c),
   and the regexes, whose one use, Fx::uncolor, is matched by hand. */
#include "btop.h"
#include <math.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>

/* ---- Fx ---- */
const char *Fx_e = "\x1b[";
const char *Fx_b = "\x1b[1m";
const char *Fx_ub = "\x1b[22m";
const char *Fx_d = "\x1b[2m";
const char *Fx_ud = "\x1b[22m";
const char *Fx_i = "\x1b[3m";
const char *Fx_ui = "\x1b[23m";
const char *Fx_ul = "\x1b[4m";
const char *Fx_uul = "\x1b[24m";
const char *Fx_bl = "\x1b[5m";
const char *Fx_ubl = "\x1b[25m";
const char *Fx_s = "\x1b[9m";
const char *Fx_us = "\x1b[29m";
const char *Fx_reset_base = "\x1b[0m";
char *Fx_reset;

/* Fx::color_regex is "\033\[\d+;?\d?;?\d*;?\d*;?\d*(m){1}". Between "\033["
   and the "m" is a run of digits and ';', which that pattern takes whole when
   it starts with a digit, has at most four ';', and, with four, has at most
   one digit between the first and the second. regex_replace drops each
   match, left to right. */
static int color_seq_len(const char *s) {
	int i = 2, semis = 0, seg1 = 0, seg = 0;
	if (s[0] != 27 || s[1] != '[' || !(s[2] >= '0' && s[2] <= '9')) return 0;
	while ((s[i] >= '0' && s[i] <= '9') || s[i] == ';') {
		if (s[i] == ';') { semis++; seg++; }
		else if (seg == 1) seg1++;
		i++;
	}
	if (s[i] != 'm' || semis > 4 || (semis == 4 && seg1 > 1)) return 0;
	return i + 1;
}

char *fx_uncolor(const char *s) {
	Buf b;
	char *r;
	memset(&b, 0, sizeof b);
	while (*s) {
		int k = *s == 27 ? color_seq_len(s) : 0;
		if (k) s += k;
		else { b_addc(&b, *s); s++; }
	}
	r = b_tmp(&b);
	b_free(&b);
	return r;
}

/* ---- Mv ---- */
char *mv_to(int line, int col) { return tf("\x1b[%d;%df", line, col); }
char *mv_r(int x) { return tf("\x1b[%dC", x); }
char *mv_l(int x) { return tf("\x1b[%dD", x); }
char *mv_u(int x) { return tf("\x1b[%dA", x); }
char *mv_d(int x) { return tf("\x1b[%dB", x); }
const char *Mv_save = "\x1b[s";
const char *Mv_restore = "\x1b[u";

/* ---- Term ---- */
int term_initialized, term_width, term_height;
char *term_fg, *term_bg, *term_current_tty;
const char *term_hide_cursor = "\x1b[?25l";
const char *term_show_cursor = "\x1b[?25h";
const char *term_alt_screen = "\x1b[?1049h";
const char *term_normal_screen = "\x1b[?1049l";
const char *term_clear = "\x1b[2J\x1b[0;0f";
const char *term_clear_end = "\x1b[0J";
const char *term_clear_begin = "\x1b[1J";
const char *term_mouse_on = "\x1b[?1002h\x1b[?1015h\x1b[?1006h";
const char *term_mouse_off = "\x1b[?1002l\x1b[?1015l\x1b[?1006l";
const char *term_mouse_direct_on = "\x1b[?1003h";
const char *term_mouse_direct_off = "\x1b[?1003l";
const char *term_sync_start = "\x1b[?2026h";
const char *term_sync_end = "\x1b[?2026l";

static struct termios initial_settings;

static int term_echo(int on) {
	struct termios settings;
	if (tcgetattr(0, &settings)) return 0;
	if (on) settings.c_lflag |= ECHO;
	else settings.c_lflag &= ~ECHO;
	return 0 == tcsetattr(0, TCSANOW, &settings);
}

static int term_linebuffered(int on) {
	struct termios settings;
	if (tcgetattr(0, &settings)) return 0;
	if (on) settings.c_lflag |= ICANON;
	else {
		settings.c_lflag &= ~ICANON;
		settings.c_cc[VMIN] = 0;
		settings.c_cc[VTIME] = 0;
	}
	if (tcsetattr(0, TCSANOW, &settings)) return 0;
	return 1;
}

/* BTOP_SIZE=ROWSxCOLS fixes the size (the tests' frames); else the
   terminal's, as btop asks it. */
int term_refresh(int only_check) {
	static int uses_dev_tty;
	struct winsize wsize;
	int w = 0, h = 0;
	const char *fixed = getenv("BTOP_SIZE");
	memset(&wsize, 0, sizeof wsize);
	if (fixed && *fixed) {
		h = atoi(fixed);
		if (strchr(fixed, 'x')) w = atoi(strchr(fixed, 'x') + 1);
	}
	else {
		if (uses_dev_tty || ioctl(1, TIOCGWINSZ, &wsize) < 0 || (wsize.ws_col == 0 && wsize.ws_row == 0)) {
			int dev_tty;
			logger_error("Couldn't determine terminal size of \"STDOUT_FILENO\"!");
			dev_tty = open("/dev/tty", O_RDONLY);
			if (dev_tty != -1) {
				ioctl(dev_tty, TIOCGWINSZ, &wsize);
				close(dev_tty);
			}
			else {
				logger_error("Couldn't determine terminal size of \"/dev/tty\"!");
				return 0;
			}
			uses_dev_tty = 1;
		}
		w = wsize.ws_col;
		h = wsize.ws_row;
	}
	if (term_width != w || term_height != h) {
		if (!only_check) {
			term_width = w;
			term_height = h;
		}
		return 1;
	}
	return 0;
}

void term_get_min_size(const char *boxes, int *w, int *h) {
	int cpu = scontains(boxes, "cpu"), mem = scontains(boxes, "mem");
	int net = scontains(boxes, "net"), proc = scontains(boxes, "proc");
	int width = 0, height;
	if (mem) width = mem_min_width;
	else if (net) width = mem_min_width;
	width += (proc ? proc_min_width : 0);
	if (cpu && width < cpu_min_width) width = cpu_min_width;
	height = (cpu ? cpu_min_height : 0);
	if (proc) height += proc_min_height;
	else height += (mem ? mem_min_height : 0) + (net ? net_min_height : 0);
	*w = width;
	*h = height;
}

int term_init(void) {
	if (!term_initialized) {
		term_initialized = isatty(0) ? 1 : 0;
		if (term_initialized) {
			char *tty;
			tcgetattr(0, &initial_settings);
			tty = ttyname(0);
			sset(&term_current_tty, tty ? tty : "unknown");
			term_echo(0);
			term_linebuffered(0);
			term_refresh(0);
			fputs(term_alt_screen, stdout);
			fputs(term_hide_cursor, stdout);
			fputs(!cfg_getB("disable_mouse") ? term_mouse_on : term_mouse_off, stdout);
			fflush(stdout);
			global_resized = 0;
		}
	}
	return term_initialized;
}

void term_restore(void) {
	if (term_initialized) {
		tcsetattr(0, TCSANOW, &initial_settings);
		fputs(term_mouse_off, stdout);
		fputs(term_clear, stdout);
		fputs(Fx_reset, stdout);
		fputs(term_normal_screen, stdout);
		fputs(term_show_cursor, stdout);
		fflush(stdout);
		term_initialized = 0;
	}
}

/* ---- UTF-8, as glibc's mbstowcs takes it in a UTF-8 locale: -1 for a
   sequence it refuses ---- */
int utf8_next(const char *s, int *i) {
	const unsigned char *p = (const unsigned char *)s + *i;
	int c = p[0], n, k, min;
	if (c < 0x80) { *i += 1; return c; }
	if (c >= 0xc2 && c <= 0xdf) { n = 1; c &= 0x1f; min = 0x80; }
	else if (c >= 0xe0 && c <= 0xef) { n = 2; c &= 0x0f; min = 0x800; }
	else if (c >= 0xf0 && c <= 0xf4) { n = 3; c &= 0x07; min = 0x10000; }
	else return -1;
	for (k = 1; k <= n; k++) {
		if ((p[k] & 0xc0) != 0x80) return -1;
		c = (c << 6) | (p[k] & 0x3f);
	}
	if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) return -1;
	*i += n + 1;
	return c;
}

/* the code points of s, or -1 if mbstowcs would refuse it */
static int to_wide(const char *s, VecI *w) {
	int i = 0, c;
	while (s[i]) {
		c = utf8_next(s, &i);
		if (c < 0) return -1;
		vpush(*w, c);
	}
	return w->n;
}

static int utf8_len(int c) { return c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4; }

static void utf8_put(Buf *b, int c) {
	if (c < 0x80) b_addc(b, c);
	else if (c < 0x800) { b_addc(b, 0xc0 | (c >> 6)); b_addc(b, 0x80 | (c & 63)); }
	else if (c < 0x10000) { b_addc(b, 0xe0 | (c >> 12)); b_addc(b, 0x80 | ((c >> 6) & 63)); b_addc(b, 0x80 | (c & 63)); }
	else { b_addc(b, 0xf0 | (c >> 18)); b_addc(b, 0x80 | ((c >> 12) & 63)); b_addc(b, 0x80 | ((c >> 6) & 63)); b_addc(b, 0x80 | (c & 63)); }
}

int ulen(const char *s, int wide) {
	int n = 0;
	if (wide) return wide_ulen(s);
	for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++;
	return n;
}

int wide_ulen(const char *s) {
	VecI w;
	int chars = 0, i;
	if (!*s) return 0;
	memset(&w, 0, sizeof w);
	if (to_wide(s, &w) < 1) { vfree(w); return ulen(s, 0); }
	for (i = 0; i < w.n; i++) chars += widechar_wcwidth(w.a[i]);
	vfree(w);
	return chars;
}

char *replace_ascii_control(const char *str, int replacement) {
	VecI w;
	Buf b;
	char *r;
	int i;
	if (!*str) return ts(str);
	memset(&w, 0, sizeof w);
	if (to_wide(str, &w) < 1) {
		r = ts(str);
		for (i = 0; r[i]; i++) if ((signed char)r[i] < 0x20) r[i] = (char)replacement;
		vfree(w);
		return r;
	}
	memset(&b, 0, sizeof b);
	for (i = 0; i < w.n; i++) {
		int c = w.a[i];
		if (widechar_wcwidth(c) <= 1 && c < 0x20) c = replacement;
		utf8_put(&b, c);
	}
	r = b_tmp(&b);
	b_free(&b);
	vfree(w);
	return r;
}

/* btop's wide uresize pops characters until the width fits, then converts
   back into a string sized to the number of characters left, which keeps
   only the whole characters that fit in that many bytes (the rest of its
   std::string is 0 bytes, which a C string cannot hold: they are left
   out here). */
char *uresize(const char *str, int len, int wide) {
	int x, i;
	if (len < 1 || !*str) return ts("");
	if (wide) {
		VecI w;
		Buf b;
		char *r;
		int total = 0, nchars, bytes = 0;
		memset(&w, 0, sizeof w);
		if (to_wide(str, &w) < 1) { vfree(w); return uresize(str, len, 0); }
		vpush(w, 0);                    /* mbstowcs's 0, which btop's vector holds */
		for (i = 0; i < w.n; i++) total += widechar_wcwidth(w.a[i]);
		while (w.n > 0 && total > len) { w.n--; total -= widechar_wcwidth(w.a[w.n]); }
		nchars = w.n;
		memset(&b, 0, sizeof b);
		for (i = 0; i < w.n && w.a[i]; i++) {
			int k = utf8_len(w.a[i]);
			if (bytes + k > nchars) break;
			utf8_put(&b, w.a[i]);
			bytes += k;
		}
		r = b_tmp(&b);
		b_free(&b);
		vfree(w);
		return r;
	}
	for (x = 0, i = 0; str[i]; i++) {
		if (((unsigned char)str[i] & 0xC0) != 0x80) x++;
		if (x >= len + 1) return tsn(str, i);
	}
	return ts(str);
}

char *luresize(const char *str, int len, int wide) {
	int x = 0, last_pos = 0, i;
	int n = (int)strlen(str);
	if (len < 1 || !n) return ts("");
	for (i = n - 1; i > 0; i--) {
		unsigned char c = (unsigned char)str[i];
		if (wide && c > 0xef) {
			x += 2;
			last_pos = i - 1 > 0 ? i - 1 : 0;
		}
		else if ((c & 0xC0) != 0x80) {
			x++;
			last_pos = i;
		}
		if (x >= len) return ts(str + last_pos);
	}
	return ts(str);
}

char *s_replace(const char *str, const char *from, const char *to) {
	/* btop finds `from` again from the start after each replacement */
	char *out = ts(str);
	int fl = (int)strlen(from);
	int p;
	if (!fl) return out;
	while ((p = sfind(out, from)) >= 0)
		out = tcat(tsn(out, p), to, out + p + fl, (char *)0);
	return out;
}

int s_contains_ic(const char *str, const char *find) {
	int n = (int)strlen(str), k = (int)strlen(find), i, j;
	if (!k) return n > 0;   /* std::search of an empty range gives begin, != end unless str is empty */
	for (i = 0; i + k <= n; i++) {
		for (j = 0; j < k; j++) {
			int a = str[i + j], b = find[j];
			if (a >= 'a' && a <= 'z') a -= 32;
			if (b >= 'a' && b <= 'z') b -= 32;
			if (a != b) break;
		}
		if (j == k) return 1;
	}
	return 0;
}

int isbool(const char *s) { return is_in(s, "true", "false", "True", "False", (char *)0); }
int stobool(const char *s) { return is_in(s, "true", "True", (char *)0); }

char *ltrim(const char *s, const char *t) {
	int k = (int)strlen(t);
	if (k) while (strncmp(s, t, (size_t)k) == 0) s += k;
	return ts(s);
}

char *rtrim(const char *s, const char *t) {
	int n = (int)strlen(s), k = (int)strlen(t);
	if (k) while (n >= k && strncmp(s + n - k, t, (size_t)k) == 0) n -= k;
	return tsn(s, n);
}

char *trim(const char *s, const char *t) { return ltrim(rtrim(s, t), t); }

char *ljust(const char *str, int x, int utf, int wide, int limit) {
	if (utf) {
		if (limit && ulen(str, wide) > x) return uresize(str, x, wide);
		return tcat(str, tsp(maxi(x - ulen(str, 0), 0)), (char *)0);
	}
	if (limit && (int)strlen(str) > x) return tsn(str, x);
	return tcat(str, tsp(maxi(x - (int)strlen(str), 0)), (char *)0);
}

char *rjust(const char *str, int x, int utf, int wide, int limit) {
	if (utf) {
		if (limit && ulen(str, wide) > x) return uresize(str, x, wide);
		return tcat(tsp(maxi(x - ulen(str, 0), 0)), str, (char *)0);
	}
	if (limit && (int)strlen(str) > x) return tsn(str, x);
	return tcat(tsp(maxi(x - (int)strlen(str), 0)), str, (char *)0);
}

char *cjust(const char *str, int x, int utf, int wide, int limit) {
	int d;
	if (utf) {
		if (limit && ulen(str, wide) > x) return uresize(str, x, wide);
		d = x - ulen(str, 0);
	}
	else {
		if (limit && (int)strlen(str) > x) return tsn(str, x);
		d = x - (int)strlen(str);
	}
	return tcat(tsp(maxi((int)ceil((double)d / 2), 0)), str, tsp(maxi((int)floor((double)d / 2), 0)), (char *)0);
}

char *trans(const char *str) {
	Buf b;
	const char *p = str, *q;
	char *r;
	if (!strchr(str, ' ')) return ts(str);
	memset(&b, 0, sizeof b);
	while ((q = strchr(p, ' '))) {
		int x = 0;
		b_addn(&b, p, (int)(q - p));
		while (q[x] == ' ') x++;
		b_add(&b, mv_r(x));
		p = q + x;
	}
	b_add(&b, p);
	r = b_tmp(&b);
	b_free(&b);
	return r;
}

char *sec_to_dhms(u64 seconds, int no_days, int no_seconds) {
	u64 days = seconds / 86400, hours, minutes;
	seconds %= 86400;
	hours = seconds / 3600; seconds %= 3600;
	minutes = seconds / 60; seconds %= 60;
	return tcat(!no_days && days > 0 ? tcat(tu64(days), "d ", (char *)0) : "",
		hours < 10 ? "0" : "", tu64(hours), ":",
		minutes < 10 ? "0" : "", tu64(minutes),
		!no_seconds ? tcat(":", seconds < 10 ? "0" : "", tu64(seconds), (char *)0) : "",
		(char *)0);
}

static const char *mebiUnits_bit[] = { "bit", "Kib", "Mib", "Gib", "Tib", "Pib", "Eib", "Zib", "Yib", "Rib", "Qib" };
static const char *mebiUnits_byte[] = { "Byte", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB", "ZiB", "YiB", "RiB", "QiB" };
static const char *megaUnits_bit[] = { "bit", "kb", "Mb", "Gb", "Tb", "Pb", "Eb", "Zb", "Yb", "Rb", "Qb" };
static const char *megaUnits_byte[] = { "Byte", "kB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB", "RB", "QB" };

char *floating_humanizer(u64 value, int shorten, int start, int bit, int per_second) {
	char *out;
	int mult = bit ? 8 : 1, mega = cfg_getB("base_10_sizes"), n;
	const char **units;
	if (bit && per_second) {
		const char *b10 = cfg_getS("base_10_bitrate");
		if (seq(b10, "True")) mega = 1;
		else if (seq(b10, "False")) mega = 0;
	}
	units = bit ? (mega ? megaUnits_bit : mebiUnits_bit) : (mega ? megaUnits_byte : mebiUnits_byte);
	value *= (u64)(100 * mult);
	if (mega) {
		while (value >= 100000) { value /= 1000; start++; }
	}
	else {
		while (value >= 102400) { value >>= 10; start++; }
	}
	out = tu64(value);
	n = (int)strlen(out);
	if (!mega && n == 4 && start > 0) {
		out = tcat(tsn(out, 2), ".", tsn(out + 2, 1), (char *)0);
	}
	else if (n == 3 && start > 0) {
		out = tcat(tsn(out, 1), ".", out + 1, (char *)0);
	}
	else if (n >= 2) {
		out = tsn(out, n - 2);
	}
	if (!*out) out = ts("0");

	if (shorten) {
		int has_sep = strchr(out, '.') != 0;
		if (has_sep) out = tf("%.1f", stod_(out));
		if ((int)strlen(out) > 3) {
			if (has_sep) out = tf("%.0f", stod_(out));
			else {
				out = tf("%d.0", out[0] - '0');
				start++;
			}
		}
		out = tcat(out, tsn(units[start], 1), (char *)0);
	}
	else out = tcat(out, " ", units[start], (char *)0);

	if (per_second) out = tcat(out, bit ? "ps" : "/s", (char *)0);
	return out;
}

/* BTOP_TIME=SECONDS fixes the clock (the tests' frames) */
static time_t now_(void) {
	const char *fixed = getenv("BTOP_TIME");
	if (fixed && *fixed) return (time_t)strtoll(fixed, 0, 10);
	return time(0);
}

char *strf_time(const char *strf) {
	time_t t = now_();
	struct tm *bt = localtime(&t);
	char buf[256];
	size_t n;
	if (!bt || !*strf) return ts("");
#ifdef __C4IX__
	/* C4IX's strftime has no %X (the locale's time): the C locale's */
	strf = s_replace(strf, "%X", "%H:%M:%S");
#endif
	n = strftime(buf, sizeof buf, strf, bt);
	return tsn(buf, (int)n);
}

char *hostname_(void) {
	char host[64];
	memset(host, 0, sizeof host);
	gethostname(host, sizeof host);
	host[sizeof host - 1] = 0;
	return ts(host);
}

char *username_(void) {
	const char *user = getenv("LOGNAME");
	if (!user || !*user) user = getenv("USER");
	return ts(user ? user : "");
}

u64 time_s(void) { return (u64)now_(); }

u64 time_ms(void) {
	struct timespec ts_;
	if (getenv("BTOP_TIME") && *getenv("BTOP_TIME")) return (u64)now_() * 1000;
	clock_gettime(CLOCK_REALTIME, &ts_);
	return (u64)ts_.tv_sec * 1000 + (u64)ts_.tv_nsec / 1000000;
}

u64 time_micros(void) {
	struct timespec ts_;
	clock_gettime(CLOCK_REALTIME, &ts_);
	return (u64)ts_.tv_sec * 1000000 + (u64)ts_.tv_nsec / 1000;
}

u64 uptime_micros(void) {
	struct timespec ts_;
	if (clock_gettime(CLOCK_MONOTONIC, &ts_) != 0) return 0;
	return (u64)ts_.tv_sec * 1000000 + (u64)ts_.tv_nsec / 1000;
}

void sleep_ms(int ms) {
	struct timespec ts_;
	ts_.tv_sec = ms / 1000;
	ts_.tv_nsec = (long)(ms % 1000) * 1000000L;
	nanosleep(&ts_, 0);
}

void celsius_to(i64 celsius, const char *scale, i64 *out, const char **unit) {
	if (seq(scale, "celsius")) { *out = celsius; *unit = "\xc2\xb0" "C"; }
	else if (seq(scale, "fahrenheit")) { *out = (i64)round((double)celsius * 1.8 + 32); *unit = "\xc2\xb0" "F"; }
	else if (seq(scale, "kelvin")) { *out = (i64)round((double)celsius + 273.15); *unit = "K "; }
	else if (seq(scale, "rankine")) { *out = (i64)round((double)celsius * 1.8 + 491.67); *unit = "\xc2\xb0" "R"; }
	else { *out = 0; *unit = ""; }
}
