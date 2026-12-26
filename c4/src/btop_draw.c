/* btop_draw.c -- btop's src/btop_draw.cpp in C, without the GPU box.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   Each box's draw returns a temporary; what btop keeps across updates
   (boxes, graphs, meters, the banner, the clock) is kept here. */
#include "btop.h"
#include <math.h>
#include <time.h>

const char *Symbols_h_line = "\xe2\x94\x80";
const char *Symbols_v_line = "\xe2\x94\x82";
const char *Symbols_dotted_v_line = "\xe2\x95\x8e";
const char *Symbols_left_up = "\xe2\x94\x8c";
const char *Symbols_right_up = "\xe2\x94\x90";
const char *Symbols_left_down = "\xe2\x94\x94";
const char *Symbols_right_down = "\xe2\x94\x98";
const char *Symbols_round_left_up = "\xe2\x95\xad";
const char *Symbols_round_right_up = "\xe2\x95\xae";
const char *Symbols_round_left_down = "\xe2\x95\xb0";
const char *Symbols_round_right_down = "\xe2\x95\xaf";
const char *Symbols_title_left_down = "\xe2\x94\x98";
const char *Symbols_title_right_down = "\xe2\x94\x94";
const char *Symbols_title_left = "\xe2\x94\x90";
const char *Symbols_title_right = "\xe2\x94\x8c";
const char *Symbols_div_right = "\xe2\x94\xa4";
const char *Symbols_div_left = "\xe2\x94\x9c";
const char *Symbols_div_up = "\xe2\x94\xac";
const char *Symbols_div_down = "\xe2\x94\xb4";
const char *Symbols_up = "\xe2\x86\x91";
const char *Symbols_down = "\xe2\x86\x93";
const char *Symbols_left = "\xe2\x86\x90";
const char *Symbols_right = "\xe2\x86\x92";
const char *Symbols_enter = "\xe2\x86\xb5";
const char *Symbols_meter = "\xe2\x96\xa0";
const char *Symbols_superscript[10] = {
	"\xe2\x81\xb0", "\xc2\xb9", "\xc2\xb2", "\xc2\xb3", "\xe2\x81\xb4",
	"\xe2\x81\xb5", "\xe2\x81\xb6", "\xe2\x81\xb7", "\xe2\x81\xb8", "\xe2\x81\xb9"
};

static const char *gs_braille_up[25] = {
	" ", "\xe2\xa2\x80", "\xe2\xa2\xa0", "\xe2\xa2\xb0", "\xe2\xa2\xb8",
	"\xe2\xa1\x80", "\xe2\xa3\x80", "\xe2\xa3\xa0", "\xe2\xa3\xb0", "\xe2\xa3\xb8",
	"\xe2\xa1\x84", "\xe2\xa3\x84", "\xe2\xa3\xa4", "\xe2\xa3\xb4", "\xe2\xa3\xbc",
	"\xe2\xa1\x86", "\xe2\xa3\x86", "\xe2\xa3\xa6", "\xe2\xa3\xb6", "\xe2\xa3\xbe",
	"\xe2\xa1\x87", "\xe2\xa3\x87", "\xe2\xa3\xa7", "\xe2\xa3\xb7", "\xe2\xa3\xbf"
};
static const char *gs_braille_down[25] = {
	" ", "\xe2\xa0\x88", "\xe2\xa0\x98", "\xe2\xa0\xb8", "\xe2\xa2\xb8",
	"\xe2\xa0\x81", "\xe2\xa0\x89", "\xe2\xa0\x99", "\xe2\xa0\xb9", "\xe2\xa2\xb9",
	"\xe2\xa0\x83", "\xe2\xa0\x8b", "\xe2\xa0\x9b", "\xe2\xa0\xbb", "\xe2\xa2\xbb",
	"\xe2\xa0\x87", "\xe2\xa0\x8f", "\xe2\xa0\x9f", "\xe2\xa0\xbf", "\xe2\xa2\xbf",
	"\xe2\xa1\x87", "\xe2\xa1\x8f", "\xe2\xa1\x9f", "\xe2\xa1\xbf", "\xe2\xa3\xbf"
};
#define B_LO "\xe2\x96\x97"   /* ▗ */
#define B_HI "\xe2\x96\x90"   /* ▐ */
#define B_LL "\xe2\x96\x96"   /* ▖ */
#define B_LH "\xe2\x96\x84"   /* ▄ */
#define B_TR "\xe2\x96\x9f"   /* ▟ */
#define B_LF "\xe2\x96\x8c"   /* ▌ */
#define B_BL "\xe2\x96\x99"   /* ▙ */
#define B_FU "\xe2\x96\x88"   /* █ */
#define B_UR "\xe2\x96\x9d"   /* ▝ */
#define B_UL "\xe2\x96\x98"   /* ▘ */
#define B_UH "\xe2\x96\x80"   /* ▀ */
#define B_TL "\xe2\x96\x9c"   /* ▜ */
#define B_TB "\xe2\x96\x9b"   /* ▛ */
#define T_1  "\xe2\x96\x91"   /* ░ */
#define T_2  "\xe2\x96\x92"   /* ▒ */
static const char *gs_block_up[25] = {
	" ", B_LO, B_LO, B_HI, B_HI, B_LL, B_LH, B_LH, B_TR, B_TR, B_LL, B_LH, B_LH, B_TR, B_TR,
	B_LF, B_BL, B_BL, B_FU, B_FU, B_LF, B_BL, B_BL, B_FU, B_FU
};
static const char *gs_block_down[25] = {
	" ", B_UR, B_UR, B_HI, B_HI, B_UL, B_UH, B_UH, B_TL, B_TL, B_UL, B_UH, B_UH, B_TL, B_TL,
	B_LF, B_TB, B_TB, B_FU, B_FU, B_LF, B_TB, B_TB, B_FU, B_FU
};
static const char *gs_tty[25] = {
	" ", T_1, T_1, T_2, T_2, T_1, T_1, T_2, T_2, B_FU, T_1, T_2, T_2, T_2, B_FU,
	T_2, T_2, T_2, B_FU, B_FU, T_2, B_FU, B_FU, B_FU, B_FU
};

const char **graph_symbols(const char *name) {
	if (seq(name, "braille_up")) return gs_braille_up;
	if (seq(name, "braille_down")) return gs_braille_down;
	if (seq(name, "block_up")) return gs_block_up;
	if (seq(name, "block_down")) return gs_block_down;
	if (seq(name, "tty_up") || seq(name, "tty_down")) return gs_tty;
	logger_error("graph_symbols.at(%s): no such symbols", name);
	return gs_braille_up;
}

/* ---- the banner ---- */
const char *global_banner_src[6][2] = {
	{"#E62525", "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97 \xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97 \xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97 \xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97"},
	{"#CD2121", "\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97\xe2\x95\x9a\xe2\x95\x90\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x90\xe2\x95\x9d\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x97    \xe2\x96\x88\xe2\x96\x88\xe2\x95\x97"},
	{"#B31D1D", "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x9d   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x9d \xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97"},
	{"#9A1919", "\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x97   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x9d  \xe2\x95\x9a\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x9d\xe2\x95\x9a\xe2\x95\x90\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x90\xe2\x95\x9d"},
	{"#801414", "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x9d   \xe2\x96\x88\xe2\x96\x88\xe2\x95\x91   \xe2\x95\x9a\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x95\x94\xe2\x95\x9d\xe2\x96\x88\xe2\x96\x88\xe2\x95\x91        \xe2\x95\x9a\xe2\x95\x90\xe2\x95\x9d    \xe2\x95\x9a\xe2\x95\x90\xe2\x95\x9d"},
	{"#000000", "\xe2\x95\x9a\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x9d    \xe2\x95\x9a\xe2\x95\x90\xe2\x95\x9d    \xe2\x95\x9a\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x90\xe2\x95\x9d \xe2\x95\x9a\xe2\x95\x90\xe2\x95\x9d"},
};

char *draw_banner_gen(int y, int x, int centered, int redraw) {
	static Buf banner;
	static int width;
	int z;
	if (redraw) b_clear(&banner);
	if (!banner.n) {
		const char *oc = "";
		int lowcolor = cfg_getB("lowcolor"), tty_mode = cfg_getB("tty_mode");
		for (z = 0; z < 6; ) {
			const char *line = global_banner_src[z][1];
			int w = ulen(line, 0), i, n = (int)strlen(line);
			const char *fg, *bg;
			if (w > width) width = w;
			if (tty_mode) {
				fg = z > 2 ? "\x1b[31m" : "\x1b[91m";
				bg = z > 2 ? "\x1b[90m" : "\x1b[37m";
			}
			else {
				int bg_i = 120 - z * 12;
				fg = theme_hex_to_color(global_banner_src[z][0], lowcolor, "fg");
				bg = theme_dec_to_color(bg_i, bg_i, bg_i, lowcolor, "fg");
			}
			for (i = 0; i < n; i += 3) {
				const char *letter, *b_color;
				if (line[i] == ' ') {
					letter = mv_r(1);
					i -= 2;
				}
				else letter = tsn(line + i, 3);
				b_color = seq(letter, "\xe2\x96\x88") ? fg : bg;
				if (!seq(b_color, oc)) b_add(&banner, b_color);
				b_add(&banner, letter);
				oc = b_color;
			}
			if (++z < 6) b_cat(&banner, mv_l(ulen(line, 0)), mv_d(1), (char *)0);
		}
		b_cat(&banner, mv_r(18 - (int)strlen(BTOP_VERSION)), theme_c("main_fg"), Fx_b, Fx_i, "v", BTOP_VERSION, Fx_reset, (char *)0);
	}
	if (redraw) return ts("");
	return tcat(centered ? mv_to(y, term_width / 2 - width / 2) : mv_to(y, x), b_str(&banner), (char *)0);
}

/* ---- TextEdit ---- */
void textedit_init(TextEdit *t, const char *text, int numeric) {
	t->numeric = numeric;
	sset(&t->text, text);
	t->pos = (int)strlen(t->text);
	t->upos = ulen(t->text, 0);
}

static void te_set(TextEdit *t, const char *s) { sset(&t->text, s); }

int textedit_command(TextEdit *t, const char *key) {
	int tl = (int)strlen(t->text);
	if (seq(key, "left") && t->upos > 0) {
		t->upos--;
		t->pos = (int)strlen(uresize(t->text, t->upos, 0));
	}
	else if (seq(key, "right") && t->pos < tl) {
		t->upos++;
		t->pos = (int)strlen(uresize(t->text, t->upos, 0));
	}
	else if (seq(key, "home") && tl && t->pos > 0) {
		t->pos = t->upos = 0;
	}
	else if (seq(key, "end") && tl && t->pos < tl) {
		t->pos = tl;
		t->upos = ulen(t->text, 0);
	}
	else if (seq(key, "backspace") && t->pos > 0) {
		if (t->pos == tl) {
			te_set(t, uresize(t->text, --t->upos, 0));
			t->pos = (int)strlen(t->text);
		}
		else {
			char *first = uresize(t->text, --t->upos, 0);
			t->pos = (int)strlen(first);
			te_set(t, tcat(first, luresize(t->text + t->pos, ulen(t->text, 0) - t->upos - 1, 0), (char *)0));
		}
	}
	else if (seq(key, "delete") && t->pos < tl) {
		char *first = uresize(t->text, t->upos + 1, 0);
		te_set(t, tcat(uresize(first, ulen(first, 0) - 1, 0), t->text + strlen(first), (char *)0));
	}
	else if (seq(key, "space") && !t->numeric) {
		te_set(t, tcat(tsn(t->text, t->pos), " ", t->text + t->pos, (char *)0));
		t->pos++;
		t->upos++;
	}
	else if (ulen(key, 0) == 1) {
		if (t->numeric && !isint_(key)) return 0;
		if (strlen(key) == 1) {
			te_set(t, tcat(tsn(t->text, t->pos), key, t->text + t->pos, (char *)0));
			t->pos++;
			t->upos++;
		}
		else {
			char *first = tcat(uresize(t->text, t->upos, 0), key, (char *)0);
			te_set(t, tcat(first, t->text + t->pos, (char *)0));
			t->upos++;
			t->pos = (int)strlen(first);
		}
	}
	else return 0;
	return 1;
}

char *textedit_str(TextEdit *t, int limit) {
	char *out;
	int c_upos = t->upos, tl = (int)strlen(t->text ? t->text : "");
	if (!tl) return tcat(Fx_ul, " ", Fx_uul, (char *)0);
	if (limit > 0 && ulen(t->text, 0) + 1 > limit) {
		int half = (int)round((double)limit / 2);
		char *first;
		if (t->upos + half > ulen(t->text, 0))
			first = luresize(tsn(t->text, t->pos), limit - (ulen(t->text, 0) - t->upos), 0);
		else if (t->upos - half < 1)
			first = tsn(t->text, t->pos);
		else
			first = luresize(tsn(t->text, t->pos), half, 0);
		out = tcat(first, uresize(t->text + t->pos, limit - ulen(first, 0), 0), (char *)0);
		c_upos = ulen(first, 0);
	}
	else out = ts(t->text);
	if (c_upos == 0)
		return tcat(Fx_ul, uresize(out, 1, 0), Fx_uul, luresize(out, ulen(out, 0) - 1, 0), (char *)0);
	else if (c_upos == ulen(out, 0))
		return tcat(out, Fx_ul, " ", Fx_uul, (char *)0);
	return tcat(uresize(out, c_upos, 0), Fx_ul, luresize(uresize(out, c_upos + 1, 0), 1, 0), Fx_uul,
		luresize(out, ulen(out, 0) - c_upos - 1, 0), (char *)0);
}

void textedit_clear(TextEdit *t) { sset(&t->text, ""); }

/* ---- createBox ---- */
char *draw_createBox(int x, int y, int width, int height, const char *line_color, int fill,
	const char *title, const char *title2, int num) {
	Buf out;
	char *r;
	int tty_mode = cfg_getB("tty_mode"), rounded = cfg_getB("rounded_corners"), hpos, k;
	const char *numbering, *right_up, *left_up, *right_down, *left_down;
	if (!line_color || !*line_color) line_color = theme_c("div_line");
	numbering = num == 0 ? "" : tcat(theme_c("hi_fg"), tty_mode ? titoa(num) : Symbols_superscript[clampi(num, 0, 9)], (char *)0);
	right_up = tty_mode || !rounded ? Symbols_right_up : Symbols_round_right_up;
	left_up = tty_mode || !rounded ? Symbols_left_up : Symbols_round_left_up;
	right_down = tty_mode || !rounded ? Symbols_right_down : Symbols_round_right_down;
	left_down = tty_mode || !rounded ? Symbols_left_down : Symbols_round_left_down;
	memset(&out, 0, sizeof out);
	b_cat(&out, Fx_reset, line_color, (char *)0);
	for (k = 0; k < 2; k++) {
		hpos = k ? y + height - 1 : y;
		b_cat(&out, mv_to(hpos, x), trep(Symbols_h_line, width - 1), (char *)0);
	}
	for (hpos = y + 1; hpos < y + height - 1; hpos++)
		b_cat(&out, mv_to(hpos, x), Symbols_v_line, fill ? tsp(width - 2) : mv_r(width - 2), Symbols_v_line, (char *)0);
	b_cat(&out, mv_to(y, x), left_up, mv_to(y, x + width - 1), right_up,
		mv_to(y + height - 1, x), left_down, mv_to(y + height - 1, x + width - 1), right_down, (char *)0);
	if (title && *title)
		b_cat(&out, mv_to(y, x + 2), Symbols_title_left, Fx_b, numbering, theme_c("title"), title, Fx_ub,
			line_color, Symbols_title_right, (char *)0);
	if (title2 && *title2)
		b_cat(&out, mv_to(y + height - 1, x + 2), Symbols_title_left_down, Fx_b, numbering, theme_c("title"), title2, Fx_ub,
			line_color, Symbols_title_right_down, (char *)0);
	b_cat(&out, Fx_reset, mv_to(y + 1, x + 1), (char *)0);
	r = b_tmp(&out);
	b_free(&out);
	return r;
}

/* ---- the clock ---- */
int draw_update_clock(int force) {
	static time_t c_time;
	static int clock_len;
	static char *clock_str;
	static char *user, *host;
	const char *clock_format = cfg_getS("clock_format");
	int cpu_bottom, y, width;
	const char *title_left, *title_right;
	char *cs;
	Buf out;
	time_t n_time;
	if (!cpu_shown || !*clock_format) {
		if (!*clock_format && global_clock && *global_clock) sset(&global_clock, "");
		return 0;
	}
	if (!user) { user = xstrdup(username_()); host = xstrdup(hostname_()); }
	n_time = (time_t)time_s();
	if (!force && n_time == c_time) return 0;
	c_time = n_time;
	cs = strf_time(clock_format);
	if (!force && clock_str && seq(cs, clock_str)) return 0;
	sset(&clock_str, cs);

	cpu_bottom = cfg_getB("cpu_bottom");
	y = cpu_bottom ? cpu_y + cpu_height - 1 : cpu_y;
	width = cpu_width;
	title_left = cpu_bottom ? Symbols_title_left_down : Symbols_title_left;
	title_right = cpu_bottom ? Symbols_title_right_down : Symbols_title_right;

	/* clock_custom_format, in the order libstdc++'s unordered_map gives
	   these three keys: /uptime, /host, /user */
	cs = ts(clock_str);
	if (scontains(cs, "/uptime")) {
		char *upstr = sec_to_dhms((u64)system_uptime(), 0, 0);
		if ((int)strlen(upstr) > 8) upstr[strlen(upstr) - 3] = 0;
		cs = s_replace(cs, "/uptime", upstr);
	}
	if (scontains(cs, "/host")) cs = s_replace(cs, "/host", host);
	if (scontains(cs, "/user")) cs = s_replace(cs, "/user", user);
	cs = uresize(cs, maxi(10, width - 66 - (term_width >= 100 && cfg_getB("show_battery") && cpu_has_battery ? 22 : 0)), 0);
	sset(&clock_str, cs);

	memset(&out, 0, sizeof out);
	if ((int)strlen(clock_str) != clock_len) {
		if (!global_resized && clock_len > 0)
			b_cat(&out, mv_to(y, cpu_x + (width / 2) - (clock_len / 2)), Fx_ub, theme_c("cpu_box"), trep(Symbols_h_line, clock_len), (char *)0);
		clock_len = (int)strlen(clock_str);
	}
	b_cat(&out, mv_to(y, cpu_x + (width / 2) - (clock_len / 2)), Fx_ub, theme_c("cpu_box"), title_left,
		theme_c("title"), Fx_b, clock_str, theme_c("cpu_box"), Fx_ub, title_right, (char *)0);
	sset(&global_clock, b_str(&out));
	b_free(&out);
	return 1;
}

/* ---- Meter ---- */
void meter_init(Meter *m, int width, const char *color_gradient, int invert) {
	meter_free(m);
	m->width = width;
	sset(&m->color_gradient, color_gradient);
	m->invert = invert;
}

void meter_free(Meter *m) {
	int i;
	for (i = 0; i < 101; i++) { free(m->cache[i]); m->cache[i] = 0; }
	free(m->color_gradient);
	m->color_gradient = 0;
	m->width = 0;
}

const char *meter_str(Meter *m, int value) {
	Buf out;
	int i;
	if (m->width < 1) return "";
	value = clampi(value, 0, 100);
	if (m->cache[value] && *m->cache[value]) return m->cache[value];
	memset(&out, 0, sizeof out);
	for (i = 1; i <= m->width; i++) {
		int y = (int)round((double)i * 100.0 / m->width);
		if (value >= y) b_cat(&out, theme_g(m->color_gradient)[m->invert ? 100 - y : y], Symbols_meter, (char *)0);
		else {
			b_cat(&out, theme_c("meter_bg"), trep(Symbols_meter, m->width + 1 - i), (char *)0);
			break;
		}
	}
	b_add(&out, Fx_reset);
	free(m->cache[value]);
	m->cache[value] = b_take(&out);
	return m->cache[value];
}

/* ---- Graph ---- */
static Buf *grow_row(Graph *g, int which, int i) { return &g->graphs[which].a[i]; }

static void graph_create(Graph *g, VecLL *data, int data_offset) {
	int n = data->n;
	int mult = ((unsigned)(n - data_offset) > 1u);
	const char **graph_symbol = graph_symbols(tcat(g->symbol, "_", g->invert ? "down" : "up", (char *)0));
	int result[2];
	const float mod = g->height == 1 ? 0.3f : 0.1f;
	i64 data_value = 0;
	int i, horizon;
	if (mult && data_offset > 0) {
		g->last = data->a[data_offset - 1];
		if (g->max_value > 0) g->last = clampll((g->last + g->offset) * 100 / g->max_value, 0, 100);
	}
	for (i = data_offset; i < n; i++) {
		if (!g->tty_mode && mult) g->current = !g->current;
		if (i < 0) {
			data_value = 0;
			g->last = 0;
		}
		else {
			data_value = data->a[i];
			if (g->max_value > 0) data_value = clampll((data_value + g->offset) * 100 / g->max_value, 0, 100);
		}
		for (horizon = 0; horizon < g->height; horizon++) {
			const int cur_high = g->height > 1 ? (int)round(100.0 * (g->height - horizon) / g->height) : 100;
			const int cur_low = g->height > 1 ? (int)round(100.0 * (g->height - (horizon + 1)) / g->height) : 0;
			int ai;
			for (ai = 0; ai < 2; ai++) {
				i64 value = ai == 0 ? g->last : data_value;
				const int clamp_min = (g->no_zero && horizon == g->height - 1 && !(mult && i == data_offset && ai == 0)) ? 1 : 0;
				if (value >= cur_high) result[ai] = 4;
				else if (value <= cur_low) result[ai] = clamp_min;
				else result[ai] = clampi((int)roundf((float)(value - cur_low) * 4 / (cur_high - cur_low) + mod), clamp_min, 4);
			}
			if (g->height == 1) {
				Buf *row = grow_row(g, g->current, horizon);
				if (result[0] + result[1] == 0) b_add(row, mv_r(1));
				else {
					if (*g->color_gradient) b_add(row, theme_g(g->color_gradient)[clampll(g->last > data_value ? g->last : data_value, 0, 100)]);
					b_add(row, graph_symbol[result[0] * 5 + result[1]]);
				}
			}
			else b_add(grow_row(g, g->current, horizon), graph_symbol[result[0] * 5 + result[1]]);
		}
		if (mult && i >= 0) g->last = data_value;
	}
	g->last = data_value;
	b_clear(&g->out);
	if (g->height == 1) b_add(&g->out, b_str(grow_row(g, g->current, 0)));
	else {
		for (i = 1; i <= g->height; i++) {
			if (i > 1) b_cat(&g->out, mv_d(1), mv_l(g->width), (char *)0);
			if (*g->color_gradient)
				b_add(&g->out, g->invert ? theme_g(g->color_gradient)[i * 100 / g->height] : theme_g(g->color_gradient)[100 - ((i - 1) * 100 / g->height)]);
			b_add(&g->out, b_str(g->invert ? grow_row(g, g->current, g->height - i) : grow_row(g, g->current, i - 1)));
		}
	}
	if (*g->color_gradient) b_add(&g->out, Fx_reset);
}

void graph_free(Graph *g) {
	int k, i;
	for (k = 0; k < 2; k++) {
		for (i = 0; i < g->graphs[k].n; i++) b_free(&g->graphs[k].a[i]);
		vfree(g->graphs[k]);
	}
	b_free(&g->out);
	free(g->color_gradient);
	free(g->symbol);
	memset(g, 0, sizeof *g);
}

void graph_init(Graph *g, int width, int height, const char *color_gradient, VecLL *data,
	const char *symbol, int invert, int no_zero, i64 max_value, i64 offset) {
	int value_width, data_offset, i, n = data ? data->n : 0;
	graph_free(g);
	g->width = width;
	g->height = height;
	sset(&g->color_gradient, color_gradient);
	g->invert = invert;
	g->no_zero = no_zero;
	g->offset = offset;
	g->current = 1;
	if (cfg_getB("tty_mode") || seq(symbol, "tty")) sset(&g->symbol, "tty");
	else if (!seq(symbol, "default")) sset(&g->symbol, symbol);
	else sset(&g->symbol, cfg_getS("graph_symbol"));
	if (seq(g->symbol, "tty")) g->tty_mode = 1;
	if (max_value == 0 && offset > 0) max_value = 100;
	g->max_value = max_value;
	value_width = g->tty_mode ? n : (int)ceil((double)n / 2);
	data_offset = value_width > width ? n - width * (g->tty_mode ? 1 : 2) : 0;
	if (!g->tty_mode && (n - data_offset) % 2 != 0) data_offset--;
	for (i = 0; i < height * 2; i++) {
		Buf row;
		if (g->tty_mode && i % 2 != g->current) continue;
		memset(&row, 0, sizeof row);
		if (value_width < width) b_add(&row, trep(height == 1 ? mv_r(1) : " ", width - value_width));
		vpush(g->graphs[i % 2 != 0], row);
	}
	if (n == 0) return;
	graph_create(g, data, data_offset);
}

static void buf_erase_front(Buf *b, int k) {
	if (k > b->n) k = b->n;
	if (k <= 0) return;
	memmove(b->p, b->p + k, (size_t)(b->n - k));
	b->n -= k;
	b->p[b->n] = 0;
}

const char *graph_update(Graph *g, VecLL *data, int data_same) {
	int i;
	if (data_same) return b_str(&g->out);
	if (!g->tty_mode) g->current = !g->current;
	for (i = 0; i < g->height; i++) {
		Buf *row = grow_row(g, g->current, i);
		const char *s = b_str(row);
		if (g->height == 1 && row->n > 1 && s[1] == '[') {
			if (row->n > 3 && s[3] == 'C') buf_erase_front(row, 4);
			else buf_erase_front(row, sfindc(s, 'm') + 4);
		}
		else if (row->n > 0 && s[0] == ' ') buf_erase_front(row, 1);
		else buf_erase_front(row, 3);
	}
	graph_create(g, data, data->n - 1);
	return b_str(&g->out);
}

const char *graph_str(Graph *g) { return b_str(&g->out); }

/* ======================================================================
   Cpu
   ====================================================================== */
static int cpu_width_p = 100, cpu_height_p = 32;
int cpu_min_width = 60, cpu_min_height = 8;
int cpu_x = 1, cpu_y = 1, cpu_width = 20, cpu_height;
static int b_columns, b_column_size, cpu_b_x, cpu_b_y, cpu_b_width, cpu_b_height;
static float max_observed_pwr = 1.0f;
static int graph_up_height, graph_low_height, graph_up_width, graph_low_width;
int cpu_shown = 1, cpu_redraw = 1;
static int mid_line;
char *cpu_box;
static Graph graph_upper, graph_lower;          /* graphs_upper[0], graphs_lower[0] */
static Meter cpu_meter;
typedef VEC(Graph) VecGraph;
static VecGraph core_graphs, temp_graphs;

static void graphs_clear(VecGraph *v) {
	int i;
	for (i = 0; i < v->n; i++) graph_free(&v->a[i]);
	vfree(*v);
}

static Graph *graphs_add(VecGraph *v) {
	Graph z;
	memset(&z, 0, sizeof z);
	vpush(*v, z);
	return &vback(*v);
}

static const char *graph_bg_of(const char *graph_symbol) {
	return graph_symbols(seq(graph_symbol, "default") ? tcat(cfg_getS("graph_symbol"), "_up", (char *)0) : tcat(graph_symbol, "_up", (char *)0))[6];
}

static int cpu_enabled(cpu_info *cpu, int num) {
	int i;
	if (!cpu->has_active_cpus) return 1;
	for (i = 0; i < cpu->active_cpus.n; i++) if (cpu->active_cpus.a[i] == num) return 1;
	return 0;
}

static VecLL empty_deque;
static VecLL *vv_at(VecVLL *v, int i) {
	if (i >= 0 && i < v->n) return &v->a[i];
	logger_error("safeVal() called with invalid index: [%d] (Compile btop with DEBUG=true for more extensive logging!)", i);
	empty_deque.n = 0;
	return &empty_deque;
}

char *cpu_draw(cpu_info *cpu, int force_redraw, int data_same) {
	int show_temps, show_watts, single_graph, hide_cores, extra_width, tty_mode, cpu_bottom;
	const char *graph_up_field, *graph_lo_field, *graph_symbol, *graph_bg, *temp_scale;
	i64 safe_cpu_temp_max;
	const char *title_left, *title_right;
	static int bat_pos, bat_len;
	VecLL *total;
	Buf out;
	char *r;
	int max_row, n_gpus_to_show = 0, cx, cy, cc, core_width, n;

	if (runner_stopping) return ts("");
	if (force_redraw) cpu_redraw = 1;
	show_temps = cfg_getB("check_temp") && cpu_got_sensors;
	show_watts = cfg_getB("show_cpu_watts") && cpu_supports_watts;
	single_graph = cfg_getB("cpu_single_graph");
	hide_cores = show_temps && (cpu_cpu_temp_only || !cfg_getB("show_coretemp"));
	extra_width = hide_cores ? maxi(6, 6 * b_column_size) : (b_columns == 1 && !show_temps) ? 8 : 0;
	graph_up_field = cfg_getS("cpu_graph_upper");
	if (seq(graph_up_field, "Auto") || !vs_contains(&cpu_available_fields, graph_up_field)) graph_up_field = "total";
	graph_lo_field = cfg_getS("cpu_graph_lower");
	if (seq(graph_lo_field, "Auto") || !vs_contains(&cpu_available_fields, graph_lo_field)) graph_lo_field = graph_up_field;
	tty_mode = cfg_getB("tty_mode");
	graph_symbol = tty_mode ? "tty" : cfg_getS("graph_symbol_cpu");
	graph_bg = graph_bg_of(graph_symbol);
	temp_scale = cfg_getS("temp_scale");
	cpu_bottom = cfg_getB("cpu_bottom");
	safe_cpu_temp_max = cpu->temp_max <= 0 ? 90 : cpu->temp_max;
	title_left = tcat(theme_c("cpu_box"), cpu_bottom ? Symbols_title_left_down : Symbols_title_left, (char *)0);
	title_right = tcat(theme_c("cpu_box"), cpu_bottom ? Symbols_title_right_down : Symbols_title_right, (char *)0);
	total = cpu_percent_of(cpu, "total");
	if (!total->n || !vv_at(&cpu->core_percent, 0)->n || (show_temps && !vv_at(&cpu->temp, 0)->n)) return ts("");

	memset(&out, 0, sizeof out);

	if (cpu_redraw) {
		int button_y, is_proc_focused, is_proc_focused_and_in_tree, graph_default_width, cpu_meter_width;
		char *update;
		mid_line = (!single_graph && !seq(graph_up_field, graph_lo_field));
		graph_up_height = single_graph ? cpu_height - 2 : (int)ceil((double)(cpu_height - 2) / 2) - (mid_line && cpu_height % 2 != 0);
		graph_low_height = cpu_height - 2 - graph_up_height - mid_line;
		button_y = cpu_bottom ? cpu_y + cpu_height - 1 : cpu_y;
		is_proc_focused = (cfg_getB("follow_process") && cfg_getI("followed_pid") == cfg_getI("detailed_pid")) || cfg_getI("proc_selected") > 0;
		is_proc_focused_and_in_tree = is_proc_focused && cfg_getB("proc_tree");
		b_add(&out, cpu_box ? cpu_box : "");

		b_cat(&out, mv_to(button_y, cpu_x + 10), title_left, theme_c("hi_fg"), Fx_b, "m", theme_c("title"), "enu", Fx_ub, title_right, (char *)0);
		mouse_map("m", button_y, cpu_x + 11, 1, 4);
		b_cat(&out, mv_to(button_y, cpu_x + 16), title_left, theme_c("hi_fg"), Fx_b, "p", theme_c("title"), "reset ",
			cfg_current_preset < 0 ? "*" : titoa(cfg_current_preset), Fx_ub, title_right, (char *)0);
		mouse_map("p", button_y, cpu_x + 17, 1, 8);
		update = tcat(titoa(cfg_getI("update_ms")), "ms", (char *)0);
		b_cat(&out, mv_to(button_y, cpu_x + cpu_width - (int)strlen(update) - 8), title_left, Fx_b,
			theme_c(is_proc_focused_and_in_tree ? "inactive_fg" : "hi_fg"), "- ",
			theme_c(is_proc_focused_and_in_tree ? "inactive_fg" : "title"), update,
			theme_c(is_proc_focused_and_in_tree ? "inactive_fg" : "hi_fg"), " +", Fx_ub, title_right, (char *)0);
		mouse_map("-", button_y, cpu_x + cpu_width - (int)strlen(update) - 7, 1, 2);
		mouse_map("+", button_y, cpu_x + cpu_width - 5, 1, 2);

		if (cpu_container_engine)
			b_cat(&out, mv_to(button_y, cpu_x + 28), title_left, theme_c("title"), cpu_container_engine, title_right, (char *)0);

		graph_default_width = cpu_x + cpu_width - cpu_b_width - 3;
		graph_up_width = graph_default_width;
		graph_init(&graph_upper, graph_up_width, graph_up_height, "cpu", cpu_percent_of(cpu, graph_up_field), graph_symbol, 0, 1, 0, 0);
		if (!single_graph) {
			graph_low_width = graph_default_width;
			graph_init(&graph_lower, graph_low_width, graph_low_height, "cpu", cpu_percent_of(cpu, graph_lo_field), graph_symbol, cfg_getB("cpu_invert_lower"), 1, 0, 0);
		}

		cpu_meter_width = cpu_b_width - (show_temps ? 23 - (b_column_size <= 1 && b_columns == 1 ? 6 : 0) : 11);
		if (show_watts) cpu_meter_width -= 6;
		meter_init(&cpu_meter, cpu_meter_width, "cpu", 0);

		if (mid_line) {
			b_cat(&out, mv_to(cpu_y + graph_up_height + 1, cpu_x), Fx_ub, theme_c("cpu_box"), Symbols_div_left, theme_c("div_line"),
				trep(Symbols_h_line, cpu_width - cpu_b_width - 2), Symbols_div_right,
				mv_to(cpu_y + graph_up_height + 1, cpu_x + ((cpu_width - cpu_b_width) / 2) - (int)((strlen(graph_up_field) + strlen(graph_lo_field)) / 2) - 4),
				theme_c("main_fg"), graph_up_field, mv_r(1), "\xe2\x96\xb2\xe2\x96\xbc", mv_r(1), graph_lo_field, (char *)0);
		}

		if (b_column_size > 0 || extra_width > 0) {
			graphs_clear(&core_graphs);
			for (n = 0; n < cpu->core_percent.n; n++)
				graph_init(graphs_add(&core_graphs), 5 * b_column_size + extra_width, 1, "cpu", &cpu->core_percent.a[n], graph_symbol, 0, 0, 0, 0);
		}

		if (show_temps) {
			graphs_clear(&temp_graphs);
			graph_init(graphs_add(&temp_graphs), 5, 1, "temp", vv_at(&cpu->temp, 0), graph_symbol, 0, 0, safe_cpu_temp_max, -23);
			if (!hide_cores && b_column_size > 1) {
				for (n = 1; n < cpu->temp.n; n++)
					graph_init(graphs_add(&temp_graphs), 5, 1, "temp", vv_at(&cpu->temp, n), graph_symbol, 0, 0, safe_cpu_temp_max, -23);
			}
		}
	}

	/* the battery */
	if (cfg_getB("show_battery") && cpu_has_battery) {
		static int old_percent, inited;
		static long old_seconds;
		static float old_watts;
		static char *old_status;
		static Meter bat_meter;
		const char *status = cpu_bat_status ? cpu_bat_status : "";
		if (!inited) { meter_init(&bat_meter, 10, "cpu", 1); inited = 1; }
		if (cpu_redraw || cpu_bat_percent != old_percent || (cpu_bat_watts != old_watts && cfg_getB("show_battery_watts"))
			|| cpu_bat_seconds != old_seconds || !old_status || !seq(status, old_status)) {
			char *str_time, *str_percent, *str_watts;
			const char *bat_symbol;
			int current_len, current_pos;
			old_percent = cpu_bat_percent;
			old_watts = cpu_bat_watts;
			old_seconds = cpu_bat_seconds;
			sset(&old_status, status);
			str_time = cpu_bat_seconds > 0 ? sec_to_dhms((u64)cpu_bat_seconds, 0, 1) : ts("");
			str_percent = tcat(titoa(cpu_bat_percent), "%", (char *)0);
			str_watts = (cpu_bat_watts != -1 && cfg_getB("show_battery_watts")) ? tf("%.2fW", cpu_bat_watts) : ts("");
			bat_symbol = seq(status, "charging") ? "\xe2\x96\xb2" : seq(status, "discharging") ? "\xe2\x96\xbc"
				: seq(status, "full") ? "\xe2\x96\xa0" : "\xe2\x97\x8b";
			current_len = (term_width >= 100 ? 11 : 0) + (int)strlen(str_time) + (int)strlen(str_percent) + (int)strlen(str_watts)
				+ (int)strlen(titoa(cfg_getI("update_ms")));
			current_pos = term_width - current_len - 17;
			if ((bat_pos != current_pos || bat_len != current_len) && bat_pos > 0 && !cpu_redraw)
				b_cat(&out, mv_to(cpu_y, bat_pos), Fx_ub, theme_c("cpu_box"), trep(Symbols_h_line, bat_len + 4), (char *)0);
			bat_pos = current_pos;
			bat_len = current_len;
			b_cat(&out, mv_to(cpu_y, bat_pos), title_left, theme_c("title"), Fx_b, "BAT", bat_symbol, " ", str_percent,
				term_width >= 100 ? tcat(Fx_ub, " ", meter_str(&bat_meter, cpu_bat_percent), Fx_b, (char *)0) : "",
				*str_time ? tcat(" ", theme_c("title"), str_time, (char *)0) : "",
				*str_watts ? tcat(" ", theme_c("title"), Fx_b, str_watts, (char *)0) : "",
				Fx_ub, title_right, (char *)0);
		}
	}
	else if (bat_pos > 0) {
		b_cat(&out, mv_to(cpu_y, bat_pos), Fx_ub, theme_c("cpu_box"), trep(Symbols_h_line, bat_len + 4), (char *)0);
		bat_pos = bat_len = 0;
	}

	/* the graphs, the clock and the meter */
	{
		int freq_range;
		b_cat(&out, Fx_ub, mv_to(cpu_y + 1, cpu_x + 1), (char *)0);
		b_add(&out, graph_update(&graph_upper, cpu_percent_of(cpu, graph_up_field), data_same || cpu_redraw));
		if (!single_graph) {
			b_add(&out, mv_to(cpu_y + graph_up_height + 1 + mid_line, cpu_x + 1));
			b_add(&out, graph_update(&graph_lower, cpu_percent_of(cpu, graph_lo_field), data_same || cpu_redraw));
		}
		if (cfg_getB("show_uptime")) {
			char *upstr = sec_to_dhms((u64)system_uptime(), 0, 0);
			if ((int)strlen(upstr) > 8) {
				upstr[strlen(upstr) - 3] = 0;
				upstr = trans(upstr);
			}
			b_cat(&out, mv_to(cpu_y + (single_graph || !cfg_getB("cpu_invert_lower") ? 1 : cpu_height - 2), cpu_x + 2),
				theme_c("graph_text"), "up", mv_r(1), upstr, (char *)0);
		}
		freq_range = seq(cfg_getS("freq_mode"), "range");
		if (cfg_getB("show_cpu_freq") && cpu_cpuHz && *cpu_cpuHz)
			b_cat(&out, mv_to(cpu_b_y, cpu_b_x + cpu_b_width - (freq_range ? 20 : 10)), Fx_ub, theme_c("div_line"),
				trep(Symbols_h_line, (freq_range ? 17 : 7) - (int)strlen(cpu_cpuHz)),
				Symbols_title_left, Fx_b, theme_c("title"), cpu_cpuHz, Fx_ub, theme_c("div_line"), Symbols_title_right, (char *)0);

		b_cat(&out, mv_to(cpu_b_y + 1, cpu_b_x + 1), theme_c("main_fg"), Fx_b, "CPU ", meter_str(&cpu_meter, (int)vback(*total)),
			theme_g("cpu")[clampll(vback(*total), 0, 100)], rjust(titoa(vback(*total)), 4, 0, 0, 1), theme_c("main_fg"), "%", (char *)0);
		if (show_temps) {
			VecLL *t0 = vv_at(&cpu->temp, 0);
			i64 temp;
			const char *unit, *temp_color;
			celsius_to(vback(*t0), temp_scale, &temp, &unit);
			temp_color = theme_g("temp")[clampll(vback(*t0) * 100 / safe_cpu_temp_max, 0, 100)];
			if ((b_column_size > 1 || b_columns > 1) && temp_graphs.n >= 1)
				b_cat(&out, " ", theme_c("inactive_fg"), trep(graph_bg, 5), mv_l(5), temp_color,
					graph_update(&temp_graphs.a[0], t0, data_same || cpu_redraw), (char *)0);
			b_cat(&out, temp_color, rjust(titoa(temp), 4, 0, 0, 1), theme_c("main_fg"), unit, (char *)0);
		}
		if (show_watts) {
			float cw = cpu->usage_watts < 0.0f ? 0.0f : cpu->usage_watts > 999.0f ? 999.0f : cpu->usage_watts;
			float pct;
			if (cw > max_observed_pwr) max_observed_pwr = cw;
			pct = cw / max_observed_pwr * 100.0f;
			if (pct < 0.0f) pct = 0.0f;
			if (pct > 100.0f) pct = 100.0f;
			b_cat(&out, theme_g("cached")[(int)pct], tf(" %4.*f", cw < 9.995f ? 2 : cw < 99.95f ? 1 : 0, (double)cw), theme_c("main_fg"), "W", (char *)0);
		}
		b_cat(&out, theme_c("div_line"), Symbols_v_line, (char *)0);
	}

	max_row = cpu_b_height - 3;
	max_row -= n_gpus_to_show;

	/* the cores' text and graphs */
	cx = 0; cy = 1; cc = 0; core_width = b_column_size == 0 ? 2 : 3;
	if (shared_coreCount >= 100) core_width++;
	for (n = 0; n < shared_coreCount; n++) {
		int enabled = cpu_enabled(cpu, n);
		VecLL *cp = vv_at(&cpu->core_percent, n);
		b_cat(&out, mv_to(cpu_b_y + cy + 1, cpu_b_x + cx + 1), theme_c(enabled ? "main_fg" : "inactive_fg"),
			shared_coreCount < 100 ? tcat(Fx_b, "C", Fx_ub, (char *)0) : "", ljust(titoa(n), core_width, 0, 0, 1), (char *)0);
		if ((b_column_size > 0 || extra_width > 0) && n < core_graphs.n)
			b_cat(&out, theme_c("inactive_fg"), trep(graph_bg, 5 * b_column_size + extra_width), mv_l(5 * b_column_size + extra_width),
				graph_update(&core_graphs.a[n], cp, data_same || cpu_redraw), (char *)0);
		b_add(&out, enabled ? theme_g("cpu")[clampll(vback(*cp), 0, 100)] : theme_c("inactive_fg"));
		b_cat(&out, rjust(titoa(vback(*cp)), b_column_size < 2 ? 3 : 4, 0, 0, 1), theme_c(enabled ? "main_fg" : "inactive_fg"), "%", (char *)0);
		if (show_temps && !hide_cores) {
			VecLL *core_temps = vv_at(&cpu->temp, n + 1);
			if (core_temps->n) {
				i64 last_temp = vback(*core_temps), temp;
				const char *unit, *temp_color;
				celsius_to(last_temp, temp_scale, &temp, &unit);
				temp_color = enabled ? theme_g("temp")[clampll(last_temp * 100 / safe_cpu_temp_max, 0, 100)] : theme_c("inactive_fg");
				if (b_column_size > 1 && temp_graphs.n >= n)
					b_cat(&out, " ", theme_c("inactive_fg"), trep(graph_bg, 5), mv_l(5),
						n + 1 < temp_graphs.n ? graph_update(&temp_graphs.a[n + 1], core_temps, data_same || cpu_redraw) : "", (char *)0);
				b_cat(&out, temp_color, rjust(titoa(temp), 4, 0, 0, 1), theme_c(enabled ? "main_fg" : "inactive_fg"), unit, (char *)0);
			}
		}
		b_cat(&out, theme_c("div_line"), Symbols_v_line, (char *)0);
		if ((++cy > ceil((double)shared_coreCount / b_columns) || cy == max_row) && n != shared_coreCount - 1) {
			if (++cc >= b_columns) break;
			cy = 1;
			cx = (cpu_b_width / b_columns) * cc;
		}
	}

	/* the load average */
	if (cy < cpu_b_height - 1 && cc <= b_columns) {
		const char *load_avg_pre = "Load avg:";
		char *load_avg = tf(" %.2f %.2f %.2f", cpu->load_avg[0], cpu->load_avg[1], cpu->load_avg[2]);
		int len = (int)strlen(load_avg_pre) + (int)strlen(load_avg);
		cy = cpu_b_height - 2 - n_gpus_to_show;
		b_cat(&out, mv_to(cpu_b_y + cy, cpu_b_x + 1), tsp(maxi(cpu_b_width - len - 2, 0)), theme_c("main_fg"), Fx_b,
			load_avg_pre, Fx_ub, load_avg, (char *)0);
	}

	cpu_redraw = 0;
	b_add(&out, Fx_reset);
	r = b_tmp(&out);
	b_free(&out);
	return r;
}

/* ======================================================================
   Mem
   ====================================================================== */
static int mem_width_p = 45, mem_height_p = 40;
int mem_min_width = 36, mem_min_height = 10;
int mem_x = 1, mem_y, mem_width = 20, mem_height;
static int mem_mem_width, disks_width, divider, item_height, mem_size, mem_meter, graph_height, disk_meter;
static int disks_io_h, disks_io_half;
int mem_shown = 1, mem_redraw = 1;
char *mem_box;
static Meter mem_meters[MEM_NSTATS];
static Graph mem_graphs[MEM_NSTATS];
static int has_meter[MEM_NSTATS], has_graph[MEM_NSTATS];
static Map disk_meters_used, disk_meters_free, io_graphs;   /* name -> Meter* / Graph* */

const char *mem_stat_names[MEM_NSTATS] = { "used", "available", "cached", "free", "swap_total", "swap_used", "swap_free" };
static const char *mem_names[4] = { "used", "available", "cached", "free" };
static const char *swap_names[2] = { "swap_used", "swap_free" };

int mem_stat_index(const char *name) {
	int i;
	for (i = 0; i < MEM_NSTATS; i++) if (seq(mem_stat_names[i], name)) return i;
	return -1;
}

static void free_meter(void *p) { meter_free(p); free(p); }
static void free_graph(void *p) { graph_free(p); free(p); }

static Meter *meter_in(Map *m, const char *name) {
	MapE *e = map_add(m, name);
	if (!e->val) e->val = xmalloc((int)sizeof(Meter));
	return e->val;
}

static Graph *graph_in(Map *m, const char *name) {
	MapE *e = map_add(m, name);
	if (!e->val) e->val = xmalloc((int)sizeof(Graph));
	return e->val;
}

disk_info *disk_new(void) { return xmalloc((int)sizeof(disk_info)); }

void disk_free(void *p) {
	disk_info *d = p;
	free(d->dev); free(d->name); free(d->fstype); free(d->stat);
	vfree(d->io_read); vfree(d->io_write); vfree(d->io_activity);
	free(d);
}

char *mem_draw(mem_info *mem, int force_redraw, int data_same) {
	int show_swap, swap_disk, show_disks, show_io_stat, io_mode, io_graph_combined, use_graphs, tty_mode, big_mem;
	const char *graph_symbol, *graph_bg;
	u64 totalMem;
	Buf out;
	char *r, *dividers, *up;
	int cx, cy, i;
	const char *comb_names[6];
	int ncomb = 0;

	if (runner_stopping) return ts("");
	if (force_redraw) mem_redraw = 1;
	show_swap = cfg_getB("show_swap");
	swap_disk = cfg_getB("swap_disk");
	show_disks = cfg_getB("show_disks");
	show_io_stat = cfg_getB("show_io_stat");
	io_mode = cfg_getB("io_mode");
	io_graph_combined = cfg_getB("io_graph_combined");
	use_graphs = cfg_getB("mem_graphs");
	tty_mode = cfg_getB("tty_mode");
	graph_symbol = tty_mode ? "tty" : cfg_getS("graph_symbol_mem");
	graph_bg = graph_bg_of(graph_symbol);
	totalMem = mem_get_totalMem();
	memset(&out, 0, sizeof out);

	if (mem_redraw) {
		b_add(&out, mem_box ? mem_box : "");
		for (i = 0; i < MEM_NSTATS; i++) {
			if (has_meter[i]) meter_free(&mem_meters[i]);
			if (has_graph[i]) graph_free(&mem_graphs[i]);
			has_meter[i] = has_graph[i] = 0;
		}
		map_clear(&disk_meters_free, free_meter);
		map_clear(&disk_meters_used, free_meter);
		map_clear(&io_graphs, free_graph);

		for (i = 0; i < 4; i++) {
			int k = mem_stat_index(mem_names[i]);
			if (use_graphs) { graph_init(&mem_graphs[k], mem_meter, graph_height, mem_names[i], &mem->percent[k], graph_symbol, 0, 0, 0, 0); has_graph[k] = 1; }
			else { meter_init(&mem_meters[k], mem_meter, mem_names[i], 0); has_meter[k] = 1; }
		}
		if (show_swap && mem_has_swap) {
			for (i = 0; i < 2; i++) {
				int k = mem_stat_index(swap_names[i]);
				if (use_graphs) { graph_init(&mem_graphs[k], mem_meter, graph_height, swap_names[i] + 5, &mem->percent[k], graph_symbol, 0, 0, 0, 0); has_graph[k] = 1; }
				else { meter_init(&mem_meters[k], mem_meter, swap_names[i] + 5, 0); has_meter[k] = 1; }
			}
		}

		if (show_disks) {
			MapE *e;
			if (show_io_stat || io_mode) {
				Map custom_speeds;
				int half_height = 0;
				memset(&custom_speeds, 0, sizeof custom_speeds);
				if (io_mode) {
					disks_io_h = maxi((int)floor((double)(mem_height - 2 - (mem_disk_ios * 2)) / maxi(1, mem_disk_ios)), io_graph_combined ? 1 : 2);
					half_height = (int)ceil((double)disks_io_h / 2);
					if (*cfg_getS("io_graph_speeds")) {
						VecS split = ssplit(cfg_getS("io_graph_speeds"), ' ');
						for (i = 0; i < split.n; i++) {
							VecS vals = ssplit(split.a[i], ':');
							if (vals.n == 2 && map_has(&mem->disks, vals.a[0]) && isint_(vals.a[1]) && strlen(vals.a[1]) < 10)
								map_setn(&custom_speeds, vals.a[0], stoi_(vals.a[1]));
							vfree(vals);
						}
						vfree(split);
					}
				}
				MAP_EACH(&mem->disks, e) {
					disk_info *disk = e->val;
					const char *name = e->key;
					if (!disk->io_read.n) continue;
					graph_init(graph_in(&io_graphs, tcat(name, "_activity", (char *)0)), disks_width - 6, 1, "available", &disk->io_activity, graph_symbol, 0, 0, 0, 0);
					if (io_mode) {
						i64 speed = (i64)(map_has(&custom_speeds, name) ? map_num(&custom_speeds, name) : 100) << 20;
						if (io_graph_combined) {
							VecLL combined;
							int k;
							memset(&combined, 0, sizeof combined);
							for (k = 0; k < disk->io_read.n; k++) vpush(combined, disk->io_read.a[k] + (k < disk->io_write.n ? disk->io_write.a[k] : 0));
							graph_init(graph_in(&io_graphs, name), disks_width, disks_io_h, "available", &combined, graph_symbol, 0, 1, speed, 0);
							vfree(combined);
						}
						else {
							graph_init(graph_in(&io_graphs, tcat(name, "_read", (char *)0)), disks_width, half_height, "free", &disk->io_read, graph_symbol, 0, 1, speed, 0);
							graph_init(graph_in(&io_graphs, tcat(name, "_write", (char *)0)), disks_width, disks_io_h - half_height, "used", &disk->io_write, graph_symbol, 1, 1, speed, 0);
						}
					}
				}
				map_clear(&custom_speeds, 0);
			}
			MAP_EACH(&mem->disks, e) {
				if (0 > mem_height - 2) break;
				meter_init(meter_in(&disk_meters_used, e->key), disk_meter, "used", 0);
				if (mem->disks.n * 3 <= mem_height - 1)
					meter_init(meter_in(&disk_meters_free, e->key), disk_meter, "free", 0);
			}
			b_cat(&out, mv_to(mem_y, mem_x + mem_width - 6), Fx_ub, theme_c("mem_box"), Symbols_title_left, io_mode ? Fx_b : "", theme_c("hi_fg"),
				"i", theme_c("title"), "o", Fx_ub, theme_c("mem_box"), Symbols_title_right, (char *)0);
			mouse_map("i", mem_y, mem_x + mem_width - 5, 1, 2);
		}
	}

	/* mem and swap */
	cx = 1; cy = 1;
	dividers = graph_height > 0 ? tcat(mv_l(2), theme_c("mem_box"), Symbols_div_left, theme_c("div_line"), trep(Symbols_h_line, mem_mem_width - 1),
		show_disks ? "" : theme_c("mem_box"), Symbols_div_right, mv_l(mem_mem_width - 1), theme_c("main_fg"), (char *)0) : ts("");
	up = graph_height >= 2 ? tcat(mv_l(mem_mem_width - 2), mv_u(graph_height - 1), (char *)0) : ts("");
	big_mem = mem_mem_width > 21;

	b_cat(&out, mv_to(mem_y + 1, mem_x + 2), theme_c("title"), Fx_b, "Total:", rjust(floating_humanizer(totalMem, 0, 0, 0, 0), mem_mem_width - 9, 0, 0, 1),
		Fx_ub, theme_c("main_fg"), (char *)0);
	for (i = 0; i < 4; i++) comb_names[ncomb++] = mem_names[i];
	if (show_swap && mem_has_swap && !swap_disk) { comb_names[ncomb++] = swap_names[0]; comb_names[ncomb++] = swap_names[1]; }
	for (i = 0; i < ncomb; i++) {
		const char *name = comb_names[i], *title = "";
		int k = mem_stat_index(name), offset;
		char *humanized, *graphics;
		if (cy > mem_height - 4) break;
		if (seq(name, "swap_used")) {
			if (cy > mem_height - 5) break;
			if (mem_height - cy > 6) {
				if (graph_height > 0) b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), dividers, (char *)0);
				cy += 1;
			}
			b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), theme_c("title"), Fx_b, "Swap:",
				rjust(floating_humanizer(mem->stats[MEM_SWAP_TOTAL], 0, 0, 0, 0), mem_mem_width - 8, 0, 0, 1), theme_c("main_fg"), Fx_ub, (char *)0);
			cy += 1;
			title = "Used";
		}
		else if (seq(name, "swap_free")) title = "Free";
		if (!*title) title = tcap(name);
		humanized = floating_humanizer(mem->stats[k], 0, 0, 0, 0);
		offset = maxi(0, !*dividers ? 9 - (int)strlen(humanized) : 0);
		graphics = use_graphs && has_graph[k] ? ts(graph_update(&mem_graphs[k], &mem->percent[k], mem_redraw || data_same))
			: has_meter[k] ? ts(meter_str(&mem_meters[k], (int)vback(mem->percent[k])))
			: ts("");
		if (mem_size > 2) {
			b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), dividers, tsub(title, 0, big_mem ? 10 : 5), ":",
				mv_to(mem_y + 1 + cy, mem_x + cx + mem_mem_width - 2 - (int)strlen(humanized)),
				!*dividers ? tcat(mv_l(offset), trep(" ", offset), humanized, (char *)0) : trans(humanized),
				mv_to(mem_y + 2 + cy, mem_x + cx + (graph_height >= 2 ? 0 : 1)), graphics, up,
				rjust(tcat(titoa(vback(mem->percent[k])), "%", (char *)0), 4, 0, 0, 1), (char *)0);
			cy += graph_height == 0 ? 2 : graph_height + 1;
		}
		else {
			b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), ljust(title, mem_size > 1 ? 5 : 1, 0, 0, 1), graph_height >= 2 ? "" : " ",
				graphics, theme_c("title"), rjust(humanized, mem_size > 1 ? 9 : 7, 0, 0, 1), (char *)0);
			cy += graph_height == 0 ? 1 : graph_height;
		}
	}
	if (graph_height > 0 && cy < mem_height - 2)
		b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), dividers, (char *)0);

	/* disks */
	if (show_disks) {
		Map *disks = &mem->disks;
		int big_disk = disks_width >= 25, j;
		char *hu_div;
		cx = mem_mem_width; cy = 0;
		dividers = tcat(mv_l(1), theme_c("div_line"), Symbols_div_left, trep(Symbols_h_line, disks_width), theme_c("mem_box"), Fx_ub,
			Symbols_div_right, mv_l(disks_width), (char *)0);
		hu_div = tcat(theme_c("div_line"), Symbols_h_line, theme_c("main_fg"), (char *)0);
		if (io_mode) {
			for (j = 0; j < mem->disks_order.n; j++) {
				const char *mount = mem->disks_order.a[j];
				disk_info *disk;
				char *total;
				if (!map_has(disks, mount)) continue;
				if (cy > mem_height - 3) break;
				disk = map_get(disks, mount);
				if (!disk->io_read.n) continue;
				total = floating_humanizer((u64)disk->total, !big_disk, 0, 0, 0);
				b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), dividers, theme_c("title"), Fx_b, uresize(disk->name, disks_width - 8, 0),
					mv_to(mem_y + 1 + cy, mem_x + cx + disks_width - (int)strlen(total)), trans(total), Fx_ub, (char *)0);
				if (big_disk) {
					char *used_percent = titoa(disk->used_percent);
					b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx + (int)round((double)disks_width / 2) - (int)round((double)strlen(used_percent) / 2) - 1),
						hu_div, used_percent, "%", hu_div, (char *)0);
				}
				if (map_has(&io_graphs, tcat(mount, "_activity", (char *)0))) {
					b_cat(&out, mv_to(mem_y + 2 + cy++, mem_x + 1 + cx), big_disk ? " IO% " : tcat(" IO   ", mv_l(2), (char *)0), theme_c("inactive_fg"),
						trep(graph_bg, disks_width - 6), mv_l(disks_width - 6),
						graph_update(map_get(&io_graphs, tcat(mount, "_activity", (char *)0)), &disk->io_activity, mem_redraw || data_same),
						theme_c("main_fg"), (char *)0);
				}
				if (++cy > mem_height - 3) break;
				if (io_graph_combined) {
					i64 comb_val;
					char *humanized;
					VecLL one;
					if (!map_has(&io_graphs, mount)) continue;
					comb_val = vback(disk->io_read) + vback(disk->io_write);
					humanized = tcat(vback(disk->io_write) > 0 ? "\xe2\x96\xbc" : "", vback(disk->io_read) > 0 ? "\xe2\x96\xb2" : "",
						comb_val > 0 ? tcat(mv_r(1), floating_humanizer((u64)comb_val, 1, 0, 0, 0), (char *)0) : "RW", (char *)0);
					if (disks_io_h == 1) b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), tsp(5), (char *)0);
					memset(&one, 0, sizeof one);
					vpush(one, comb_val);
					b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), graph_update(map_get(&io_graphs, mount), &one, mem_redraw || data_same),
						mv_to(mem_y + 1 + cy, mem_x + 1 + cx), theme_c("main_fg"), humanized, (char *)0);
					vfree(one);
					cy += disks_io_h;
				}
				else {
					char *human_read, *human_write;
					if (!map_has(&io_graphs, tcat(mount, "_read", (char *)0)) || !map_has(&io_graphs, tcat(mount, "_write", (char *)0))) continue;
					human_read = vback(disk->io_read) > 0 ? tcat("\xe2\x96\xb2", floating_humanizer((u64)vback(disk->io_read), 1, 0, 0, 0), (char *)0) : ts("R");
					human_write = vback(disk->io_write) > 0 ? tcat("\xe2\x96\xbc", floating_humanizer((u64)vback(disk->io_write), 1, 0, 0, 0), (char *)0) : ts("W");
					if (disks_io_h <= 3)
						b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), tsp(5), mv_to(mem_y + cy + disks_io_h, mem_x + 1 + cx), tsp(5), (char *)0);
					b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx),
						graph_update(map_get(&io_graphs, tcat(mount, "_read", (char *)0)), &disk->io_read, mem_redraw || data_same), mv_l(disks_width),
						mv_d(1), graph_update(map_get(&io_graphs, tcat(mount, "_write", (char *)0)), &disk->io_write, mem_redraw || data_same),
						mv_to(mem_y + 1 + cy, mem_x + 1 + cx), human_read, mv_to(mem_y + cy + disks_io_h, mem_x + 1 + cx), human_write, (char *)0);
					cy += disks_io_h;
				}
			}
		}
		else {
			for (j = 0; j < mem->disks_order.n; j++) {
				const char *mount = mem->disks_order.a[j];
				disk_info *disk;
				i64 comb_val;
				char *human_io, *human_total, *human_used, *human_free;
				if (!map_has(disks, mount)) continue;
				if (cy > mem_height - 3) break;
				disk = map_get(disks, mount);
				if (!disk->name || !*disk->name || !map_has(&disk_meters_used, mount)) continue;
				comb_val = disk->io_read.n ? vback(disk->io_read) + vback(disk->io_write) : 0;
				human_io = comb_val > 0 ? tcat(vback(disk->io_write) > 0 && big_disk ? "\xe2\x96\xbc" : "",
					vback(disk->io_read) > 0 && big_disk ? "\xe2\x96\xb2" : "", floating_humanizer((u64)comb_val, 1, 0, 0, 0), (char *)0) : ts("");
				human_total = floating_humanizer((u64)disk->total, !big_disk, 0, 0, 0);
				human_used = floating_humanizer((u64)disk->used, !big_disk, 0, 0, 0);
				human_free = floating_humanizer((u64)disk->free, !big_disk, 0, 0, 0);
				b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), dividers, theme_c("title"), Fx_b, uresize(disk->name, disks_width - 8, 0),
					mv_to(mem_y + 1 + cy, mem_x + cx + disks_width - (int)strlen(human_total)), trans(human_total), Fx_ub, theme_c("main_fg"), (char *)0);
				if (big_disk && *human_io)
					b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx + (int)round((double)disks_width / 2) - (int)round((double)strlen(human_io) / 2) - 1),
						hu_div, human_io, hu_div, (char *)0);
				if (++cy > mem_height - 3) break;
				if (show_io_stat && map_has(&io_graphs, tcat(mount, "_activity", (char *)0))) {
					b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), big_disk ? " IO% " : tcat(" IO   ", mv_l(2), (char *)0), theme_c("inactive_fg"),
						trep(graph_bg, disks_width - 6), theme_g("available")[clampll(vback(disk->io_activity), 50, 100)],
						mv_l(disks_width - 6), graph_update(map_get(&io_graphs, tcat(mount, "_activity", (char *)0)), &disk->io_activity, mem_redraw || data_same),
						theme_c("main_fg"), (char *)0);
					if (!big_disk) b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + cx + 1), theme_c("main_fg"), human_io, (char *)0);
					if (++cy > mem_height - 3) break;
				}
				b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx),
					big_disk ? tcat(" Used:", rjust(tcat(titoa(disk->used_percent), "%", (char *)0), 4, 0, 0, 1), (char *)0) : "U", " ",
					meter_str(map_get(&disk_meters_used, mount), disk->used_percent), rjust(human_used, big_disk ? 9 : 5, 0, 0, 1), (char *)0);
				if (++cy > mem_height - 3) break;
				if (map_has(&disk_meters_free, mount) && mem->disks.n * 3 + (show_io_stat ? mem_disk_ios : 0) <= mem_height - 1) {
					b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx),
						big_disk ? tcat(" Free:", rjust(tcat(titoa(disk->free_percent), "%", (char *)0), 4, 0, 0, 1), (char *)0) : "F", " ",
						meter_str(map_get(&disk_meters_free, mount), disk->free_percent), rjust(human_free, big_disk ? 9 : 5, 0, 0, 1), (char *)0);
					cy++;
					if (mem->disks.n * 4 + (show_io_stat ? mem_disk_ios : 0) <= mem_height - 1) cy++;
				}
			}
		}
		if (cy < mem_height - 2) b_cat(&out, mv_to(mem_y + 1 + cy, mem_x + 1 + cx), dividers, (char *)0);
	}

	mem_redraw = 0;
	b_add(&out, Fx_reset);
	r = b_tmp(&out);
	b_free(&out);
	return r;
}

/* ======================================================================
   Net
   ====================================================================== */
static int net_width_p = 45, net_height_p = 28;
int net_min_width = 36, net_min_height = 6;
int net_x = 1, net_y, net_width = 20, net_height;
static int net_b_x, net_b_y, net_b_width, net_b_height, d_graph_height, u_graph_height;
int net_shown = 1, net_redraw = 1;
enum { MAX_IFNAMSIZ = 15 };
static char *old_ip;
static Graph net_graphs[2];
static int net_has_graphs;
char *net_box;

int net_dir_index(const char *dir) { return seq(dir, "upload") ? 1 : 0; }

char *net_draw(net_info *net, int force_redraw, int data_same) {
	int net_sync, net_auto, tty_mode, swap_upload_download, i_size, d;
	const char *graph_symbol, *ip_addr, *title_left, *title_right;
	i64 down_max, up_max;
	Buf out;
	char *r;
	if (runner_stopping) return ts("");
	if (force_redraw) net_redraw = 1;
	net_sync = cfg_getB("net_sync");
	net_auto = cfg_getB("net_auto");
	tty_mode = cfg_getB("tty_mode");
	swap_upload_download = cfg_getB("swap_upload_download");
	graph_symbol = tty_mode ? "tty" : cfg_getS("graph_symbol_net");
	ip_addr = (!net->ipv4 || !*net->ipv4) ? (net->ipv6 ? net->ipv6 : "") : net->ipv4;
	if (!old_ip || !seq(old_ip, ip_addr)) {
		sset(&old_ip, ip_addr);
		net_redraw = 1;
	}
	memset(&out, 0, sizeof out);
	title_left = tcat(theme_c("net_box"), Fx_ub, Symbols_title_left, (char *)0);
	title_right = tcat(theme_c("net_box"), Fx_ub, Symbols_title_right, (char *)0);
	i_size = mini((int)strlen(net_selected_iface ? net_selected_iface : ""), MAX_IFNAMSIZ);
	down_max = net_auto ? (i64)net_graph_max[0] : ((i64)cfg_getI("net_download") << 20) / 8;
	up_max = net_auto ? (i64)net_graph_max[1] : ((i64)cfg_getI("net_upload") << 20) / 8;

	if (net_redraw) {
		b_clear(&out);
		b_add(&out, net_box ? net_box : "");
		if (net_has_graphs) { graph_free(&net_graphs[0]); graph_free(&net_graphs[1]); net_has_graphs = 0; }
		if (!net->bandwidth[0].n || !net->bandwidth[1].n) {
			b_add(&out, Fx_reset);
			r = b_tmp(&out);
			b_free(&out);
			return r;
		}
		graph_init(&net_graphs[0], net_width - net_b_width - 2, u_graph_height, "download", &net->bandwidth[0], graph_symbol,
			swap_upload_download, 1, down_max, 0);
		graph_init(&net_graphs[1], net_width - net_b_width - 2, d_graph_height, "upload", &net->bandwidth[1], graph_symbol,
			!swap_upload_download, 1, up_max, 0);
		net_has_graphs = 1;

		b_cat(&out, mv_to(net_y, net_x + net_width - i_size - 9), title_left, Fx_b, theme_c("hi_fg"), Symbols_left, "b ", theme_c("title"),
			uresize(net_selected_iface ? net_selected_iface : "", MAX_IFNAMSIZ, 0), theme_c("hi_fg"), " n", Symbols_right, title_right,
			mv_to(net_y, net_x + net_width - i_size - 15), title_left, theme_c("hi_fg"),
			net->stat[0].offset + net->stat[1].offset > 0 ? Fx_b : "", "z", theme_c("title"), "ero", title_right, (char *)0);
		mouse_map("b", net_y, net_x + net_width - i_size - 8, 1, 3);
		mouse_map("n", net_y, net_x + net_width - 6, 1, 3);
		mouse_map("z", net_y, net_x + net_width - i_size - 14, 1, 4);
		if (net_width - i_size - 20 > 6) {
			b_cat(&out, mv_to(net_y, net_x + net_width - i_size - 21), title_left, theme_c("hi_fg"), net_auto ? Fx_b : "", "a", theme_c("title"),
				"uto", title_right, (char *)0);
			mouse_map("a", net_y, net_x + net_width - i_size - 20, 1, 4);
		}
		if (net_width - i_size - 20 > 13) {
			b_cat(&out, mv_to(net_y, net_x + net_width - i_size - 27), title_left, theme_c("title"), net_sync ? Fx_b : "", "s", theme_c("hi_fg"),
				"y", theme_c("title"), "nc", title_right, (char *)0);
			mouse_map("y", net_y, net_x + net_width - i_size - 26, 1, 4);
		}
	}

	if (*ip_addr && net_width - i_size - 36 > (int)strlen(ip_addr))
		b_cat(&out, mv_to(net_y, net_x + 8), title_left, theme_c("title"), Fx_b, ip_addr, title_right, (char *)0);

	for (d = 0; d < 2; d++) {
		const char *dir = d ? "upload" : "download";
		char *speed, *speed_bits, *top, *total;
		const char *symbol = d ? "\xe2\x96\xb2" : "\xe2\x96\xbc";
		if ((!swap_upload_download && d == 0) || (swap_upload_download && d == 1))
			b_add(&out, mv_to(net_y + 1, net_x + 1));
		else
			b_add(&out, mv_to(net_y + u_graph_height + 1 + ((net_height * swap_upload_download) % 2), net_x + 1));
		b_cat(&out, graph_update(&net_graphs[d], &net->bandwidth[d], net_redraw || data_same || !net->connected),
			mv_to(net_y + 1 + (((d == 1) == (!swap_upload_download)) * (net_height - 3)), net_x + 1), Fx_ub, theme_c("graph_text"),
			floating_humanizer((u64)(d == 1 ? up_max : down_max), 1, 0, 0, 0), (char *)0);
		(void)dir;
		speed = floating_humanizer(net->stat[d].speed, 0, 0, 0, 1);
		speed_bits = net_b_width >= 20 ? floating_humanizer(net->stat[d].speed, 0, 0, 1, 1) : ts("");
		top = floating_humanizer(net->stat[d].top, 0, 0, 1, 1);
		total = floating_humanizer(net->stat[d].total, 0, 0, 0, 0);
		if ((swap_upload_download && d == 1) || (!swap_upload_download && d == 0)) {
			b_cat(&out, mv_to(net_b_y + 1, net_b_x + 1), Fx_ub, theme_c("main_fg"), symbol, " ", ljust(speed, 10, 0, 0, 1),
				net_b_width >= 20 ? rjust(tcat("(", speed_bits, ")", (char *)0), 13, 0, 0, 1) : "", (char *)0);
			if (net_b_height >= 8)
				b_cat(&out, mv_to(net_b_y + 2, net_b_x + 1), symbol, " ", "Top: ", rjust(tcat("(", top, (char *)0), net_b_width >= 20 ? 17 : 9, 0, 0, 1), ")", (char *)0);
			if (net_b_height >= 6)
				b_cat(&out, mv_to(net_b_y + 2 + (net_b_height >= 8), net_b_x + 1), symbol, " ", "Total: ", rjust(total, net_b_width >= 20 ? 16 : 8, 0, 0, 1), (char *)0);
		}
		else {
			b_cat(&out, mv_to(net_b_y + net_b_height - (net_b_height / 2), net_b_x + 1), Fx_ub, theme_c("main_fg"), symbol, " ", ljust(speed, 10, 0, 0, 1),
				net_b_width >= 20 ? rjust(tcat("(", speed_bits, ")", (char *)0), 13, 0, 0, 1) : "", (char *)0);
			if (net_b_height >= 8)
				b_cat(&out, mv_to(net_b_y + net_b_height - (net_b_height / 2) + 1, net_b_x + 1), symbol, " ", "Top: ",
					rjust(tcat("(", top, (char *)0), net_b_width >= 20 ? 17 : 9, 0, 0, 1), ")", (char *)0);
			if (net_b_height >= 6)
				b_cat(&out, mv_to(net_b_y + net_b_height - (net_b_height / 2) + 1 + (net_b_height >= 8), net_b_x + 1), symbol, " ", "Total: ",
					rjust(total, net_b_width >= 20 ? 16 : 8, 0, 0, 1), (char *)0);
		}
	}

	net_redraw = 0;
	b_add(&out, Fx_reset);
	r = b_tmp(&out);
	b_free(&out);
	return r;
}

/* ======================================================================
   Proc
   ====================================================================== */
static int proc_width_p = 55, proc_height_p = 68;
int proc_min_width = 44, proc_min_height = 16;
int proc_x, proc_y, proc_width = 20, proc_height;
int proc_start, proc_selected, proc_select_max;
int proc_shown = 1, proc_redraw = 1;
static int is_last_process_in_list;
int proc_selected_pid, proc_selected_depth;
int proc_scroll_pos;
char *proc_selected_name;
static Map p_graphs, p_wide_cmd, p_counters;   /* by pid as text: Graph*, num, num */
static int counter;
TextEdit proc_filter;
static Graph detailed_cpu_graph, detailed_mem_graph;
static int user_size, thread_size, prog_size, cmd_size, tree_size;
static int dgraph_x, dgraph_width, d_width, d_x, d_y;
static int previous_proc_banner_state;
int proc_resized;
char *proc_box;

void proc_clear_graphs(void) {
	map_clear(&p_counters, 0);
	map_clear(&p_graphs, free_graph);
}

int proc_selection(const char *cmd_key) {
	int start = cfg_getI("proc_start"), selected = cfg_getI("proc_selected"), last_selected = cfg_getI("proc_last_selected");
	int changed = 0, vim_keys, numpids;
	int select_max = cfg_getB("show_detailed") ? (cfg_getB("proc_banner_shown") ? proc_select_max - 9 : proc_select_max - 8)
		: (cfg_getB("proc_banner_shown") ? proc_select_max - 1 : proc_select_max);
	if (cfg_getB("follow_process")) {
		if (cfg_getB("show_detailed") && selected == 0 && cfg_getB("should_selection_return_to_followed")
			&& cfg_getI("detailed_pid") == cfg_getI("followed_pid")) {
			selected = cfg_getI("proc_followed");
			cfg_setB("should_selection_return_to_followed", 0);
			changed = 1;
		}
		if (!cfg_getB("pause_proc_list")) {
			cfg_flip("follow_process");
			cfg_setI("followed_pid", 0);
			cfg_setI("proc_followed", 0);
			select_max++;
		}
		proc_redraw = 1;
	}
	vim_keys = cfg_getB("vim_keys");
	numpids = proc_numpids;
	if ((seq(cmd_key, "up") || (vim_keys && seq(cmd_key, "k"))) && selected > 0) {
		if (start > 0 && selected == 1) start--;
		else selected--;
		if (cfg_getI("proc_last_selected") > 0) cfg_setI("proc_last_selected", 0);
	}
	else if (seq(cmd_key, "mouse_scroll_up") && start > 0) start = maxi(0, start - 3);
	else if (seq(cmd_key, "mouse_scroll_down") && start < numpids - select_max) start = mini(numpids - select_max, start + 3);
	else if (seq(cmd_key, "down") || (vim_keys && seq(cmd_key, "j"))) {
		if (start < numpids - select_max && selected == select_max) start++;
		else if (selected == 0 && last_selected > 0) {
			selected = last_selected;
			cfg_setI("proc_last_selected", 0);
		}
		else selected++;
	}
	else if (seq(cmd_key, "page_up")) {
		if (selected > 0 && start == 0) selected = 0;
		else start = maxi(0, start - select_max);
	}
	else if (seq(cmd_key, "page_down")) {
		if (selected > 0 && start >= numpids - select_max) selected = select_max;
		else start = clampi(start + select_max, 0, maxi(0, numpids - select_max));
	}
	else if (seq(cmd_key, "home") || (vim_keys && seq(cmd_key, "g"))) {
		start = 0;
		if (selected > 0) selected = 1;
	}
	else if (seq(cmd_key, "end") || (vim_keys && seq(cmd_key, "G"))) {
		start = maxi(0, numpids - select_max);
		if (selected > 0) selected = select_max;
	}
	else if (sstarts(cmd_key, "mousey")) {
		int mouse_y = atoi(cmd_key + 6);
		start = clampi((int)round((double)mouse_y * (numpids - select_max - 2) / (select_max - 2)), 0, maxi(0, numpids - select_max));
	}
	if (start != cfg_getI("proc_start")) { cfg_setI("proc_start", start); changed = 1; }
	if (selected != cfg_getI("proc_selected")) { cfg_setI("proc_selected", selected); changed = 1; }
	return !changed ? -1 : selected;
}

/* std::string::resize(n) on a shorter string pads with 0 bytes, which a C
   string cannot hold and a terminal does not show: the text is cut, never
   padded */
static void cut(char *s, int n) { if ((int)strlen(s) > n) s[n] = 0; }

static void proc_draw_detailed_static(Buf *out, int y, int tty_mode, int pause_proc_list, int follow_process, int vim_keys,
	const char *graph_symbol, const char *title_left, const char *title_right) {
	int alive = !proc_detailed.status || !seq(proc_detailed.status, "Dead");
	char *pid_str, *san_cmd;
	const char *dt_color, *dhi_color;
	int dmouse_x, item_fit, item_width, i, cmdsz, num_lines;
	dgraph_x = proc_x;
	dgraph_width = maxi(proc_width / 3, proc_width - 121);
	d_width = proc_width - dgraph_width - 1;
	d_x = proc_x + dgraph_width + 1;
	d_y = proc_y;
	if (alive || pause_proc_list) {
		graph_init(&detailed_cpu_graph, dgraph_width - 1, 7, "cpu", &proc_detailed.cpu_percent, graph_symbol, 0, 1, 0, 0);
		graph_init(&detailed_mem_graph, d_width / 3, 1, "", &proc_detailed.mem_bytes, graph_symbol, 0, 0, proc_detailed.first_mem, 0);
	}
	pid_str = titoa(proc_detailed.entry.pid);
	b_cat(out, mv_to(y, proc_x), theme_c("proc_box"), Symbols_div_left, Symbols_h_line, title_left, theme_c("hi_fg"), Fx_b,
		tty_mode ? "4" : Symbols_superscript[4], theme_c("title"), "proc",
		Fx_ub, title_right, trep(Symbols_h_line, proc_width - 10), Symbols_div_right,
		mv_to(d_y, dgraph_x + 2), title_left, Fx_b, theme_c("title"), pid_str, Fx_ub, title_right,
		title_left, Fx_b, theme_c("title"), uresize(proc_detailed.entry.name ? proc_detailed.entry.name : "", dgraph_width - (int)strlen(pid_str) - 7, 1),
		Fx_ub, title_right, (char *)0);
	b_cat(out, mv_to(d_y, d_x - 1), theme_c("proc_box"), Symbols_div_up, mv_to(y, d_x - 1), Symbols_div_down, theme_c("div_line"), (char *)0);
	for (i = 1; i < 8; i++) b_cat(out, mv_to(d_y + i, d_x - 1), Symbols_v_line, (char *)0);
	dt_color = !alive || proc_selected > 0 ? theme_c("inactive_fg") : theme_c("title");
	dhi_color = !alive || proc_selected > 0 ? dt_color : theme_c("hi_fg");
	dmouse_x = d_x + 2;
	b_add(out, mv_to(d_y, d_x + 1));
	if (proc_width > 55) {
		b_cat(out, Fx_ub, title_left, dhi_color, Fx_b, "t", dt_color, "erminate", Fx_ub, title_right, (char *)0);
		if (alive && proc_selected == 0) mouse_map("t", d_y, dmouse_x, 1, 9);
		dmouse_x += 11;
	}
	b_cat(out, title_left, dhi_color, Fx_b, vim_keys ? "K" : "k", dt_color, "ill", Fx_ub, title_right,
		title_left, dhi_color, Fx_b, "s", dt_color, "ignals", Fx_ub, title_right,
		title_left, dhi_color, Fx_b, "N", dt_color, "ice", Fx_ub, title_right, (char *)0);
	if (alive && proc_selected == 0) {
		mouse_map(vim_keys ? "K" : "k", d_y, dmouse_x, 1, 4);
		dmouse_x += 6;
		mouse_map("s", d_y, dmouse_x, 1, 7);
		dmouse_x += 9;
		mouse_map("N", d_y, dmouse_x, 1, 5);
		dmouse_x += 7;
	}
	if (proc_width > 77) {
		b_cat(out, title_left, follow_process ? Fx_b : "", dhi_color, "F", dt_color, "ollow", Fx_ub, title_right, (char *)0);
		if (proc_selected == 0) mouse_map("F", d_y, dmouse_x, 1, 6);
	}
	item_fit = (int)floor((double)(d_width - 2) / 10);
	item_width = (int)floor((double)(d_width - 2) / mini(item_fit, 8));
	b_cat(out, mv_to(d_y + 1, d_x + 1), Fx_b, theme_c("title"), cjust("Status:", item_width, 0, 0, 1), cjust("Elapsed:", item_width, 0, 0, 1), (char *)0);
	if (item_fit >= 3) b_add(out, cjust("IO/R:", item_width, 0, 0, 1));
	if (item_fit >= 4) b_add(out, cjust("IO/W:", item_width, 0, 0, 1));
	if (item_fit >= 5) b_add(out, cjust("Parent:", item_width, 0, 0, 1));
	if (item_fit >= 6) b_add(out, cjust("User:", item_width, 0, 0, 1));
	if (item_fit >= 7) b_add(out, cjust("Threads:", item_width, 0, 0, 1));
	if (item_fit >= 8) b_add(out, cjust("Nice:", item_width, 0, 0, 1));
	b_cat(out, mv_to(d_y + 5, d_x + 1), "C", mv_to(d_y + 6, d_x + 1), "M", mv_to(d_y + 7, d_x + 1), "D", (char *)0);
	b_cat(out, theme_c("main_fg"), Fx_ub, (char *)0);
	san_cmd = replace_ascii_control(proc_detailed.entry.cmd ? proc_detailed.entry.cmd : "", ' ');
	cmdsz = ulen(san_cmd, 1);
	num_lines = mini(3, (int)ceil((double)cmdsz / (d_width - 5)));
	for (i = 0; i < num_lines; i++)
		b_cat(out, mv_to(d_y + 5 + (num_lines == 1 ? 1 : i), d_x + 3),
			cjust(luresize(san_cmd, cmdsz - (d_width - 5) * i, 1), d_width - 5, 1, 1, 1), (char *)0);
}

static void proc_draw_static(Buf *out, int y, int height, int pause_proc_list, int follow_process, int followed_pid,
	int should_selection_return_to_followed, int vim_keys, int mem_bytes, int show_graphs, int proc_tree,
	const char *title_left, const char *title_right, const char *title_left_down, const char *title_right_down) {
	int filtering, sort_len, sort_pos, is_up_button_highlighted, mouse_x;
	const char *sorting, *down_button, *up_button, *t_color, *hi_color;
	char *filter_text;
	filtering = cfg_getB("proc_filtering");
	filter_text = filtering ? textedit_str(&proc_filter, maxi(6, proc_width - 66)) : uresize(cfg_getS("proc_filter"), maxi(6, proc_width - 66), 0);
	b_cat(out, mv_to(y, proc_x + 9), title_left, *filter_text ? Fx_b : "", theme_c("hi_fg"), "f",
		theme_c("title"), *filter_text ? tcat(" ", filter_text, (char *)0) : "ilter",
		!filtering && *filter_text ? tcat(theme_c("hi_fg"), " del", (char *)0) : "",
		filtering ? tcat(theme_c("hi_fg"), " ", Symbols_enter, (char *)0) : "", Fx_ub, title_right, (char *)0);
	if (!filtering) {
		int f_len = !*filter_text ? 6 : ulen(filter_text, 0) + 2;
		mouse_map("f", y, proc_x + 10, 1, f_len);
		if (!*filter_text && map_has(&input_mouse_mappings, "delete")) mouse_unmap("delete");
		else if (*filter_text) mouse_map("delete", y, proc_x + 11 + f_len, 1, 3);
	}
	sorting = cfg_getS("proc_sorting");
	sort_len = (int)strlen(sorting);
	sort_pos = proc_x + proc_width - sort_len - 8;
	if (proc_width > 60 + sort_len) {
		b_cat(out, mv_to(y, sort_pos - 32), title_left, pause_proc_list ? Fx_b : "", theme_c("title"), "pa", theme_c("hi_fg"), "u",
			theme_c("title"), "se", Fx_ub, title_right, (char *)0);
		mouse_map("u", y, sort_pos - 31, 1, 5);
	}
	if (proc_width > 55 + sort_len) {
		b_cat(out, mv_to(y, sort_pos - 25), title_left, cfg_getB("proc_per_core") ? Fx_b : "", theme_c("title"),
			"per-", theme_c("hi_fg"), "c", theme_c("title"), "ore", Fx_ub, title_right, (char *)0);
		mouse_map("c", y, sort_pos - 24, 1, 8);
	}
	if (proc_width > 45 + sort_len) {
		b_cat(out, mv_to(y, sort_pos - 15), title_left, cfg_getB("proc_reversed") ? Fx_b : "", theme_c("hi_fg"),
			"r", theme_c("title"), "everse", Fx_ub, title_right, (char *)0);
		mouse_map("r", y, sort_pos - 14, 1, 7);
	}
	if (proc_width > 35 + sort_len) {
		b_cat(out, mv_to(y, sort_pos - 6), title_left, cfg_getB("proc_tree") ? Fx_b : "", theme_c("title"), "tre",
			theme_c("hi_fg"), "e", Fx_ub, title_right, (char *)0);
		mouse_map("e", y, sort_pos - 5, 1, 4);
	}
	b_cat(out, mv_to(y, sort_pos), title_left, Fx_b, theme_c("hi_fg"), Symbols_left, " ", theme_c("title"), sorting, " ", theme_c("hi_fg"),
		Symbols_right, Fx_ub, title_right, (char *)0);
	mouse_map("left", y, sort_pos + 1, 1, 2);
	mouse_map("right", y, sort_pos + sort_len + 3, 1, 2);

	down_button = tcat(is_last_process_in_list ? theme_c("inactive_fg") : theme_c("hi_fg"), Symbols_down, (char *)0);
	is_up_button_highlighted = proc_selected != 0 || (follow_process && followed_pid == cfg_getI("detailed_pid") && should_selection_return_to_followed);
	up_button = tcat(is_up_button_highlighted ? theme_c("hi_fg") : theme_c("inactive_fg"), Symbols_up, (char *)0);
	t_color = proc_selected == 0 ? theme_c("inactive_fg") : theme_c("title");
	hi_color = proc_selected == 0 ? theme_c("inactive_fg") : theme_c("hi_fg");
	mouse_x = proc_x + 14;
	b_cat(out, mv_to(y + height - 1, proc_x + 1), title_left_down, Fx_b, hi_color, up_button, theme_c("title"), " select ", down_button, Fx_ub, title_right_down,
		title_left_down, Fx_b, t_color, "info ", hi_color, Symbols_enter, Fx_ub, title_right_down, (char *)0);
	if (proc_selected > 0) mouse_map("info_enter", y + height - 1, mouse_x, 1, 6);
	mouse_x += 8;
	if (proc_width > 60) {
		b_cat(out, title_left_down, Fx_b, hi_color, "t", t_color, "erminate", Fx_ub, title_right_down, (char *)0);
		if (proc_selected > 0) mouse_map("t", y + height - 1, mouse_x, 1, 9);
		mouse_x += 11;
	}
	if (proc_width > 55) {
		b_cat(out, title_left_down, Fx_b, hi_color, vim_keys ? "K" : "k", t_color, "ill", Fx_ub, title_right_down, (char *)0);
		if (proc_selected > 0) mouse_map(vim_keys ? "K" : "k", y + height - 1, mouse_x, 1, 4);
		mouse_x += 6;
	}
	b_cat(out, title_left_down, Fx_b, hi_color, "s", t_color, "ignals", Fx_ub, title_right_down, (char *)0);
	if (proc_selected > 0) mouse_map("s", y + height - 1, mouse_x, 1, 7);
	mouse_x += 9;
	b_cat(out, title_left_down, Fx_b, hi_color, "N", t_color, "ice", Fx_ub, title_right_down, (char *)0);
	if (proc_selected > 0) mouse_map("N", y + height - 1, mouse_x, 1, 5);
	mouse_x += 6;
	if (proc_width > 72) {
		b_cat(out, title_left_down, follow_process ? Fx_b : "", hi_color, "F", t_color, "ollow", Fx_ub, title_right_down, (char *)0);
		if (proc_selected > 0) mouse_map("F", y + height - 1, mouse_x, 1, 6);
	}
	if (!proc_tree)
		b_cat(out, mv_to(y + 1, proc_x + 1), theme_c("title"), Fx_b, rjust("Pid:", 8, 0, 0, 1), " ", ljust("Program:", prog_size, 0, 0, 1), " ",
			cmd_size > 0 ? ljust("Command:", cmd_size, 0, 0, 1) : "", " ", (char *)0);
	else
		b_cat(out, mv_to(y + 1, proc_x + 1), theme_c("title"), Fx_b, ljust("Tree:", tree_size, 0, 0, 1), " ", (char *)0);
	b_cat(out, thread_size > 0 ? tcat(mv_l(4), "Threads: ", (char *)0) : "", ljust("User:", user_size, 0, 0, 1), " ",
		rjust(mem_bytes ? "MemB" : "Mem%", 5, 0, 0, 1), " ", rjust("Cpu%", show_graphs ? 10 : 5, 0, 0, 1), Fx_ub, (char *)0);
}

static void proc_draw_detailed(Buf *out, int pause_proc_list, int data_same, const char *graph_bg, u64 totalMem) {
	int alive = !proc_detailed.status || !seq(proc_detailed.status, "Dead");
	int item_fit = (int)floor((double)(d_width - 2) / 10);
	int item_width = (int)floor((double)(d_width - 2) / mini(item_fit, 8));
	const char *stat_color;
	double mem_p, cp = proc_detailed.entry.cpu_p;
	char *mem_str, *cpu_str;
	cpu_str = (alive || pause_proc_list) ? tf("%4.*f", cp < 9.995f ? 2 : cp < 99.95f ? 1 : 0, cp) : ts("");
	b_cat(out, mv_to(d_y + 1, dgraph_x + 1), Fx_ub,
		graph_update(&detailed_cpu_graph, &proc_detailed.cpu_percent, proc_redraw || data_same || !alive),
		mv_to(d_y + 1, dgraph_x + 1), theme_c("title"), Fx_b, cpu_str, "%", (char *)0);
	b_cat(out, mv_to(d_y + 3, dgraph_x + 1), "C", mv_to(d_y + 4, dgraph_x + 1), "P", mv_to(d_y + 5, dgraph_x + 1), "U", (char *)0);
	stat_color = !alive ? theme_c("inactive_fg") : (proc_detailed.status && seq(proc_detailed.status, "Running") ? theme_c("proc_misc") : theme_c("main_fg"));
	b_cat(out, mv_to(d_y + 2, d_x + 1), stat_color, Fx_ub, cjust(proc_detailed.status ? proc_detailed.status : "", item_width, 0, 0, 1),
		theme_c("main_fg"), cjust(proc_detailed.elapsed ? proc_detailed.elapsed : "", item_width, 0, 0, 1), (char *)0);
	if (item_fit >= 3) b_add(out, cjust(proc_detailed.io_read ? proc_detailed.io_read : "", item_width, 0, 0, 1));
	if (item_fit >= 4) b_add(out, cjust(proc_detailed.io_write ? proc_detailed.io_write : "", item_width, 0, 0, 1));
	if (item_fit >= 5) b_add(out, cjust(proc_detailed.parent ? proc_detailed.parent : "", item_width, 1, 0, 1));
	if (item_fit >= 6) b_add(out, cjust(proc_detailed.entry.user ? proc_detailed.entry.user : "", item_width, 1, 0, 1));
	if (item_fit >= 7) b_add(out, cjust(titoa(proc_detailed.entry.threads), item_width, 0, 0, 1));
	if (item_fit >= 8) b_add(out, cjust(titoa(proc_detailed.entry.p_nice), item_width, 0, 0, 1));
	mem_p = (proc_detailed.mem_bytes.n ? (double)vback(proc_detailed.mem_bytes) : 0.0) * 100.0 / (double)totalMem;
	mem_str = tf("%.2f", mem_p);
	cut(mem_str, 4);
	if (sends(mem_str, ".")) mem_str[strlen(mem_str) - 1] = 0;
	b_cat(out, mv_to(d_y + 4, d_x + 1), theme_c("title"), Fx_b,
		rjust(tcat(item_fit > 4 ? "Memory: " : "M:", rjust(mem_str, 4, 0, 0, 1), "% ", (char *)0), (d_width / 3) - 2, 0, 0, 1),
		theme_c("inactive_fg"), Fx_ub, trep(graph_bg, d_width / 3), mv_l(d_width / 3),
		theme_c("proc_misc"), graph_update(&detailed_mem_graph, &proc_detailed.mem_bytes, proc_redraw || data_same || !alive), " ",
		theme_c("title"), Fx_b, proc_detailed.memory ? proc_detailed.memory : "", (char *)0);
}

char *proc_draw(VecProc *plist, int force_redraw, int data_same) {
	int proc_tree, show_detailed, proc_gradient, proc_colors, tty_mode, mem_bytes, vim_keys, show_graphs;
	int pause_proc_list, follow_process, followed_pid, followed, should_selection_return_to_followed, proc_banner_shown;
	const char *graph_symbol, *graph_bg;
	int y, height, select_max, numpids, restore_detailed_pid, proc_banner_changed, lc, n, pi;
	u64 totalMem;
	Buf out;
	char *r, *location, *loc_clear;

	if (runner_stopping) return ts("");
	proc_tree = cfg_getB("proc_tree");
	show_detailed = cfg_getB("show_detailed") && proc_detailed.last_pid == cfg_getI("detailed_pid");
	/* Theme::gradients.contains("proc"): the TTY theme makes no "proc" gradient */
	proc_gradient = cfg_getB("proc_gradient") && !cfg_getB("lowcolor") && theme_has_gradient("proc");
	proc_colors = cfg_getB("proc_colors");
	tty_mode = cfg_getB("tty_mode");
	graph_symbol = tty_mode ? "tty" : cfg_getS("graph_symbol_proc");
	graph_bg = graph_bg_of(graph_symbol);
	mem_bytes = cfg_getB("proc_mem_bytes");
	vim_keys = cfg_getB("vim_keys");
	show_graphs = cfg_getB("proc_cpu_graphs");
	pause_proc_list = cfg_getB("pause_proc_list");
	follow_process = cfg_getB("follow_process");
	followed_pid = cfg_getI("followed_pid");
	followed = cfg_getI("proc_followed");
	should_selection_return_to_followed = cfg_getB("should_selection_return_to_followed");
	proc_banner_shown = pause_proc_list || follow_process;
	cfg_setB("proc_banner_shown", proc_banner_shown);
	proc_start = cfg_getI("proc_start");
	proc_selected = cfg_getI("proc_selected");
	y = show_detailed ? proc_y + 8 : proc_y;
	height = show_detailed ? proc_height - 8 : proc_height;
	select_max = show_detailed ? (proc_banner_shown ? proc_select_max - 9 : proc_select_max - 8)
		: (proc_banner_shown ? proc_select_max - 1 : proc_select_max);
	totalMem = mem_get_totalMem();
	numpids = proc_numpids;
	if (force_redraw) proc_redraw = 1;
	memset(&out, 0, sizeof out);

	restore_detailed_pid = cfg_getI("restore_detailed_pid");
	if ((follow_process && (!pause_proc_list || cfg_getB("update_following"))) || restore_detailed_pid > 0) {
		int loc = 1, can_follow = 0;
		cfg_setB("update_following", 0);
		for (pi = 0; pi < plist->n; pi++) {
			proc_info *p = &plist->a[pi];
			if (p->filtered || (proc_tree && p->tree_index == plist->n)) continue;
			if (p->pid == (restore_detailed_pid > 0 ? restore_detailed_pid : followed_pid)) { can_follow = 1; break; }
			loc++;
		}
		if (can_follow) {
			const int list_middle = select_max % 2 == 0 ? select_max / 2 : select_max / 2 + 1;
			proc_start = maxi(0, loc - list_middle);
			followed = loc < list_middle ? loc : proc_start > numpids - select_max ? select_max - numpids + loc : list_middle;
			if (restore_detailed_pid == 0) {
				cfg_setI("proc_followed", followed);
				cfg_setB("should_selection_return_to_followed", should_selection_return_to_followed = 1);
			}
			proc_selected = (followed_pid != cfg_getI("detailed_pid") || restore_detailed_pid > 0) ? followed : 0;
		}
		else if (restore_detailed_pid == 0) {
			cfg_setI("followed_pid", followed_pid = 0);
			cfg_setB("follow_process", follow_process = 0);
			cfg_setB("proc_banner_shown", proc_banner_shown = pause_proc_list);
			cfg_setI("proc_followed", 0);
			if (!proc_banner_shown) select_max++;
		}
		if (restore_detailed_pid > 0) cfg_setI("restore_detailed_pid", 0);
	}

	proc_banner_changed = proc_banner_shown != previous_proc_banner_state;
	previous_proc_banner_state = proc_banner_shown;
	if (proc_banner_changed && !proc_banner_shown && proc_start + select_max - 1 == numpids) proc_selected++;
	else if (pause_proc_list && proc_selected > select_max) proc_start++;

	if (proc_selected != cfg_getI("proc_last_selected")) {
		if (proc_selected >= select_max && proc_start >= numpids - select_max) {
			proc_redraw = 1;
			is_last_process_in_list = 1;
		}
		else if (is_last_process_in_list) {
			proc_redraw = 1;
			is_last_process_in_list = 0;
		}
	}

	if (proc_redraw) {
		const char *title_left = tcat(theme_c("proc_box"), Symbols_title_left, (char *)0);
		const char *title_right = tcat(theme_c("proc_box"), Symbols_title_right, (char *)0);
		const char *title_left_down = tcat(theme_c("proc_box"), Symbols_title_left_down, (char *)0);
		const char *title_right_down = tcat(theme_c("proc_box"), Symbols_title_right_down, (char *)0);
		static const char *keys[] = { "t", "K", "k", "s", "N", "F", "enter", "info_enter", 0 };
		int k;
		b_clear(&out);
		b_add(&out, proc_box ? proc_box : "");
		for (k = 0; keys[k]; k++) mouse_unmap(keys[k]);
		user_size = proc_width < 75 ? 5 : 10;
		thread_size = proc_width < 75 ? -1 : 4;
		prog_size = proc_width > 70 ? 16 : (proc_width > 55 ? 8 : proc_width - user_size - thread_size - 33);
		cmd_size = proc_width > 55 ? proc_width - prog_size - user_size - thread_size - 33 : -1;
		tree_size = proc_width - user_size - thread_size - 23;
		if (!show_graphs) { cmd_size += 5; tree_size += 5; }
		if (show_detailed)
			proc_draw_detailed_static(&out, y, tty_mode, pause_proc_list, follow_process, vim_keys, graph_symbol, title_left, title_right);
		proc_draw_static(&out, y, height, pause_proc_list, follow_process, followed_pid, should_selection_return_to_followed,
			vim_keys, mem_bytes, show_graphs, proc_tree, title_left, title_right, title_left_down, title_right_down);
	}

	if (show_detailed) proc_draw_detailed(&out, pause_proc_list, data_same, graph_bg, totalMem);

	if (proc_start > 0 && numpids <= select_max) proc_start = 0;
	if (proc_start > numpids - select_max) proc_start = maxi(0, numpids - select_max);
	if (proc_selected > select_max) proc_selected = select_max;
	if (proc_selected > numpids) proc_selected = numpids;

	lc = 0;
	for (n = 0, pi = 0; pi < plist->n; pi++) {
		proc_info *p = &plist->a[pi];
		int is_selected, is_followed, has_graph;
		const char *c_color = "", *m_color = "", *t_color = "", *g_color = "", *end = "";
		char *san_cmd, *cpu_str, *mem_str, *threads_str, *key, *user;
		if (p->filtered || (proc_tree && p->tree_index == plist->n) || n++ < proc_start) continue;
		key = titoa(p->pid);
		is_selected = lc + 1 == proc_selected;
		is_followed = followed_pid == (int)p->pid;
		if (is_selected) {
			proc_selected_pid = (int)p->pid;
			sset(&proc_selected_name, p->name);
			proc_selected_depth = (int)p->depth;
		}
		has_graph = show_graphs ? map_has(&p_counters, key) : 0;
		if (show_graphs && ((p->cpu_p > 0 && !has_graph) || (!data_same && has_graph))) {
			if (!has_graph) {
				VecLL none;
				memset(&none, 0, sizeof none);
				graph_init(graph_in(&p_graphs, key), 5, 1, "", &none, graph_symbol, 0, 0, 0, 0);
				map_setn(&p_counters, key, 0);
			}
			else if (p->cpu_p < 0.1 && (map_add(&p_counters, key)->num += 1) >= 10) {
				if (map_has(&p_graphs, key)) { free_graph(map_get(&p_graphs, key)); map_del(&p_graphs, key); }
				map_del(&p_counters, key);
			}
			else map_setn(&p_counters, key, 0);
		}
		b_add(&out, Fx_reset);
		if (is_selected || is_followed) {
			c_color = m_color = t_color = g_color = Fx_b;
			end = Fx_ub;
			b_cat(&out, is_followed ? tcat(theme_c("followed_bg"), theme_c("followed_fg"), (char *)0)
				: tcat(theme_c("selected_bg"), theme_c("selected_fg"), (char *)0), Fx_b, (char *)0);
		}
		else {
			int calc = proc_selected > lc ? proc_selected - lc : lc - proc_selected;
			if (proc_colors) {
				const char *colors[3];
				int vals[3], i;
				end = tcat(theme_c("main_fg"), Fx_ub, (char *)0);
				vals[0] = (int)round(p->cpu_p);
				vals[1] = (int)round((double)(p->mem * 100 / totalMem));
				vals[2] = (int)p->threads / 3;
				for (i = 0; i < 3; i++) {
					int v = vals[i];
					if (proc_gradient) {
						int val = (mini(v, 100) + 100) - calc * 100 / select_max;
						if (val < 100) colors[i] = theme_g("proc_color")[maxi(0, val)];
						else colors[i] = theme_g("process")[clampi(val - 100, 0, 100)];
					}
					else colors[i] = theme_g("process")[clampi(v, 0, 100)];
				}
				c_color = colors[0]; m_color = colors[1]; t_color = colors[2];
			}
			else {
				c_color = m_color = t_color = Fx_b;
				end = Fx_ub;
			}
			if (proc_gradient) g_color = theme_g("proc")[clampi(calc * 100 / select_max, 0, 100)];
		}
		san_cmd = replace_ascii_control(p->cmd ? p->cmd : "", ' ');
		if (!map_has(&p_wide_cmd, key)) map_setn(&p_wide_cmd, key, ulen(san_cmd, 0) != ulen(san_cmd, 1));
		if (!proc_tree) {
			b_cat(&out, mv_to(y + 2 + lc, proc_x + 1), g_color, rjust(titoa(p->pid), 8, 0, 0, 1), " ",
				c_color, ljust(p->name ? p->name : "", prog_size, 1, 0, 1), " ", end,
				cmd_size > 0 ? tcat(g_color, ljust(san_cmd, cmd_size, 1, (int)map_num(&p_wide_cmd, key), 1), mv_to(y + 2 + lc, proc_x + 11 + prog_size + cmd_size), " ", (char *)0) : "",
				(char *)0);
		}
		else {
			char *prefix_pid = tcat(p->prefix ? p->prefix : "", titoa(p->pid), (char *)0);
			int width_left = tree_size;
			b_cat(&out, mv_to(y + 2 + lc, proc_x + 1), g_color, uresize(prefix_pid, width_left, 0), " ", (char *)0);
			width_left -= ulen(prefix_pid, 0);
			if (width_left > 0) {
				b_cat(&out, c_color, uresize(p->name ? p->name : "", width_left - 1, 0), end, " ", (char *)0);
				width_left -= ulen(p->name ? p->name : "", 0) + 1;
			}
			if (width_left > 7) {
				const char *cmd = width_left > 40 ? rtrim(san_cmd, " ") : (p->short_cmd ? p->short_cmd : "");
				if (*cmd && !seq(cmd, p->name ? p->name : "")) {
					b_cat(&out, g_color, "(", uresize(cmd, width_left - 3, (int)map_num(&p_wide_cmd, key)), ") ", (char *)0);
					width_left -= ulen(cmd, 1) + 3;
				}
			}
			b_cat(&out, tsp(maxi(0, width_left)), mv_to(y + 2 + lc, proc_x + 2 + tree_size), (char *)0);
		}
		cpu_str = tf("%.2f", p->cpu_p);
		if (p->cpu_p < 10 || (p->cpu_p >= 100 && p->cpu_p < 1000)) cut(cpu_str, 3);
		else if (p->cpu_p >= 10000) {
			cpu_str = tf("%.2f", p->cpu_p / 1000);
			cut(cpu_str, 3);
			if (sends(cpu_str, ".")) cpu_str[strlen(cpu_str) - 1] = 0;
			cpu_str = tcat(cpu_str, "k", (char *)0);
		}
		mem_str = mem_bytes ? floating_humanizer(p->mem, 1, 0, 0, 0) : ts("");
		if (!mem_bytes) {
			double mem_p = (double)p->mem * 100 / (double)totalMem;
			if (mem_p < 0.0) mem_p = 0.0;
			if (mem_p > 100.0) mem_p = 100.0;
			mem_str = mem_p < 0.01 ? ts("0") : tf("%.1f", mem_p);
			cut(mem_str, 3);
			if (sends(mem_str, ".")) mem_str[strlen(mem_str) - 1] = 0;
			mem_str = tcat(mem_str, "%", (char *)0);
		}
		threads_str = p->threads > 9999 ? tcat(titoa(p->threads / 1000), "K", (char *)0) : titoa(p->threads);
		user = p->user ? p->user : "";
		b_cat(&out, thread_size > 0 ? tcat(t_color, rjust(threads_str, thread_size, 0, 0, 1), " ", end, (char *)0) : "",
			g_color, ljust((int)strlen(user) > user_size ? tcat(tsn(user, user_size - 1), "+", (char *)0) : user, user_size, 0, 0, 1), " ",
			m_color, rjust(mem_str, 5, 0, 0, 1), end, " ",
			is_selected || is_followed ? "" : theme_c("inactive_fg"), show_graphs ? trep(graph_bg, 5) : "", (char *)0);
		if (map_has(&p_graphs, key)) {
			VecLL one;
			memset(&one, 0, sizeof one);
			vpush(one, p->cpu_p >= 0.1 && p->cpu_p < 5 ? 5LL : (i64)round(p->cpu_p));
			b_cat(&out, mv_l(5), c_color, graph_update(map_get(&p_graphs, key), &one, data_same), (char *)0);
			vfree(one);
		}
		b_cat(&out, end, " ", c_color, rjust(cpu_str, 4, 0, 0, 1), "  ", end, (char *)0);
		if (lc++ > height - 5) break;
		else if (lc > height - 5 && proc_banner_shown) break;
	}

	b_add(&out, Fx_reset);
	while (lc++ < height - 3) b_cat(&out, mv_to(y + lc + 1, proc_x + 1), tsp(proc_width - 2), (char *)0);
	if (proc_banner_shown) {
		/* fmt's {:^N}: centred, the odd space on the right */
		const char *msg = (pause_proc_list && follow_process) ? "Paused list and Following process"
			: pause_proc_list ? "Process list paused" : "Following process";
		int w = proc_width - 2, ml = (int)strlen(msg), left = w > ml ? (w - ml) / 2 : 0, right = w > ml ? w - ml - left : 0;
		b_cat(&out, mv_to(y + height - 2, proc_x + 1),
			(pause_proc_list && follow_process) ? theme_c("proc_banner_bg") : pause_proc_list ? theme_c("proc_pause_bg") : theme_c("proc_follow_bg"),
			theme_c("proc_banner_fg"), Fx_b, tsp(left), msg, tsp(right), Fx_reset, (char *)0);
	}

	if (numpids > select_max) {
		int i;
		proc_scroll_pos = clampi((int)round((double)proc_start * select_max / (numpids - select_max)), 0, height - 5);
		b_cat(&out, mv_to(y + 1, proc_x + proc_width - 2), Fx_b, theme_c("main_fg"), Symbols_up,
			mv_to(y + height - 2, proc_x + proc_width - 2), Symbols_down, (char *)0);
		for (i = y + 2; i < y + height - 2; i++)
			b_cat(&out, mv_to(i, proc_x + proc_width - 2), i == y + 2 + proc_scroll_pos ? "\xe2\x96\x88" : " ", (char *)0);
	}

	location = tcat(titoa(proc_start + (follow_process ? followed : proc_selected)), "/", titoa(numpids), (char *)0);
	loc_clear = trep(Symbols_h_line, 9 - (int)strlen(location));
	b_cat(&out, mv_to(y + height - 1, proc_x + proc_width - 3 - maxi(9, (int)strlen(location))), Fx_ub, theme_c("proc_box"), loc_clear,
		Symbols_title_left_down, theme_c("title"), Fx_b, location, Fx_ub, theme_c("proc_box"), Symbols_title_right_down, (char *)0);

	if (!data_same && ++counter >= 100) {
		Map *maps[3];
		int m;
		maps[0] = &p_graphs; maps[1] = &p_counters; maps[2] = &p_wide_cmd;
		counter = 0;
		for (m = 0; m < 3; m++) {
			MapE *e, *next;
			for (e = maps[m]->order; e; e = next) {
				int found = 0;
				next = e->onext;
				for (pi = 0; pi < plist->n; pi++) if (seq(titoa(plist->a[pi].pid), e->key)) { found = 1; break; }
				if (!found) {
					if (m == 0) free_graph(e->val);
					map_del(maps[m], e->key);
				}
			}
		}
	}

	if (show_detailed) {
		const int greyed_out = proc_selected_pid != cfg_getI("detailed_pid") && proc_selected > 0;
		b_cat(&out, mv_to(d_y, d_x + d_width - 10), theme_c("proc_box"), Symbols_title_left, Fx_b,
			greyed_out ? theme_c("inactive_fg") : theme_c("title"), "hide ", greyed_out ? "" : theme_c("hi_fg"), Symbols_enter,
			Fx_ub, theme_c("proc_box"), Symbols_title_right, (char *)0);
		if (!greyed_out) mouse_map("enter", d_y, d_x + d_width - 9, 1, 6);
		else mouse_unmap("enter");
	}

	if (proc_selected == 0 && proc_selected_pid != 0) {
		proc_selected_pid = 0;
		sset(&proc_selected_name, "");
	}
	proc_redraw = 0;
	b_add(&out, Fx_reset);
	r = b_tmp(&out);
	b_free(&out);
	return r;
}

/* ======================================================================
   calcSizes
   ====================================================================== */
/* vmtop's machines box (btop_collect_hv.c draws it; vm_nrows, the machines made, is its) */
int vm_mode = 0;
char *vm_box = 0;
int vm_x = 1, vm_y = 1, vm_width = 0, vm_height = 0, vm_shown = 1, vm_redraw = 1, vm_nrows = 0;

void draw_calcSizes(void) {
	const char *boxes;
	int cpu_bottom, mem_below_net, proc_left;
	cfg_unlock();
	boxes = ts(cfg_getS("shown_boxes"));
	cpu_bottom = cfg_getB("cpu_bottom");
	mem_below_net = cfg_getB("mem_below_net");
	proc_left = cfg_getB("proc_left");

	sset(&cpu_box, ""); sset(&mem_box, ""); sset(&net_box, ""); sset(&proc_box, "");
	sset(&global_clock, "");
	sset(&global_overlay, "");
	runner_pause_output = 0;
	runner_redraw = 1;
	if (!(proc_resized || global_resized)) proc_clear_graphs();
	if (menu_active) menu_redraw = 1;
	map_clear(&input_mouse_mappings, free);

	cpu_x = mem_x = net_x = proc_x = 1;
	cpu_y = mem_y = net_y = proc_y = 1;
	cpu_width = mem_width = net_width = proc_width = 0;
	cpu_height = mem_height = net_height = proc_height = 0;
	cpu_redraw = mem_redraw = net_redraw = proc_redraw = 1;

	cpu_shown = scontains(boxes, "cpu");
	mem_shown = scontains(boxes, "mem");
	net_shown = scontains(boxes, "net");
	proc_shown = scontains(boxes, "proc");

	if (cpu_shown) {
		const int show_temp = cfg_getB("check_temp") && cpu_got_sensors;
		const char *custom = cfg_getS("custom_cpu_name");
		static int hasCpuHz = -1, freq_range = -1;
		char *cpu_title, *b;
		cpu_width = (int)round((double)term_width * cpu_width_p / 100);
		cpu_height = maxi(8, (int)ceil((double)term_height * (seq(trim(boxes, " "), "cpu") ? 100 : cpu_height_p) / 100));
		cpu_x = 1;
		cpu_y = cpu_bottom ? term_height - cpu_height + 1 : 1;
		b_columns = maxi(1, (int)ceil((double)(shared_coreCount + 1) / (cpu_height - 5)));
		if (b_columns * (21 + 12 * show_temp) < cpu_width - (cpu_width / 3)) {
			b_column_size = 2;
			cpu_b_width = maxi(29, (21 + 12 * show_temp) * b_columns - (b_columns - 1));
		}
		else if (b_columns * (15 + 6 * show_temp) < cpu_width - (cpu_width / 3)) {
			b_column_size = 1;
			cpu_b_width = (15 + 6 * show_temp) * b_columns - (b_columns - 1);
		}
		else if (b_columns * (8 + 6 * show_temp) < cpu_width - (cpu_width / 3)) {
			b_column_size = 0;
		}
		else {
			b_columns = (cpu_width - cpu_width / 3) / (8 + 6 * show_temp);
			b_column_size = 0;
		}
		if (b_column_size == 0) cpu_b_width = (8 + 6 * show_temp) * b_columns + 1;
		cpu_b_height = mini(cpu_height - 2, (int)ceil((double)shared_coreCount / b_columns) + 4);
		cpu_b_x = cpu_x + cpu_width - cpu_b_width - 1;
		cpu_b_y = cpu_y + (int)ceil((double)(cpu_height - 2) / 2) - (int)ceil((double)cpu_b_height / 2) + 1;
		b = draw_createBox(cpu_x, cpu_y, cpu_width, cpu_height, theme_c("cpu_box"), 1, cpu_bottom ? "" : "cpu", cpu_bottom ? "cpu" : "", 1);
		/* btop's statics, set the first time */
		if (hasCpuHz < 0) hasCpuHz = *cpu_get_cpuHz() != 0;
		if (freq_range < 0) freq_range = seq(cfg_getS("freq_mode"), "range");
		cpu_title = uresize(!*custom ? (cpu_cpuName ? cpu_cpuName : "") : custom,
			cpu_b_width - (cfg_getB("show_cpu_freq") && hasCpuHz ? (freq_range ? 24 : 14) : 5), 0);
		b = tcat(b, draw_createBox(cpu_b_x, cpu_b_y, cpu_b_width, cpu_b_height, "", 0, cpu_title, "", 0), (char *)0);
		sset(&cpu_box, b);
	}

	if (mem_shown) {
		int show_disks = cfg_getB("show_disks"), swap_disk = cfg_getB("swap_disk"), mem_graphs_on = cfg_getB("mem_graphs");
		char *b;
		mem_width = (int)round((double)term_width * (proc_shown ? mem_width_p : 100) / 100);
		mem_height = (int)floor((double)term_height * (100 - cpu_height_p * cpu_shown - net_height_p * net_shown) / 100);
		mem_x = (proc_left && proc_shown) ? term_width - mem_width + 1 : 1;
		if (mem_below_net && net_shown) mem_y = term_height - mem_height + 1 - (cpu_bottom ? cpu_height : 0);
		else mem_y = cpu_bottom ? 1 : cpu_height + 1;
		if (show_disks) {
			mem_mem_width = (int)ceil((double)(mem_width - 3) / 2);
			mem_mem_width += mem_mem_width % 2;
			disks_width = mem_width - mem_mem_width - 2;
			divider = mem_x + mem_mem_width;
		}
		else mem_mem_width = mem_width - 1;
		item_height = mem_has_swap && !swap_disk ? 6 : 4;
		if (mem_height - (mem_has_swap && !swap_disk ? 3 : 2) > 2 * item_height) mem_size = 3;
		else if (mem_mem_width > 25) mem_size = 2;
		else mem_size = 1;
		mem_meter = maxi(0, mem_mem_width - (mem_size > 2 ? 7 : 17));
		if (mem_size == 1) mem_meter += 6;
		if (mem_graphs_on) {
			graph_height = maxi(1, (int)round((double)((mem_height - (mem_has_swap && !swap_disk ? 2 : 1)) - (mem_size == 3 ? 2 : 1) * item_height) / item_height));
			if (graph_height > 1) mem_meter += 6;
		}
		else graph_height = 0;
		if (show_disks) {
			disk_meter = maxi(-14, mem_width - mem_mem_width - 23);
			if (disks_width < 25) disk_meter += 14;
		}
		b = draw_createBox(mem_x, mem_y, mem_width, mem_height, theme_c("mem_box"), 1, "mem", "", 2);
		b = tcat(b, mv_to(mem_y, show_disks ? divider + 2 : mem_x + mem_width - 9), theme_c("mem_box"), Symbols_title_left, show_disks ? Fx_b : "",
			theme_c("hi_fg"), "d", theme_c("title"), "isks", Fx_ub, theme_c("mem_box"), Symbols_title_right, (char *)0);
		mouse_map("d", mem_y, show_disks ? divider + 3 : mem_x + mem_width - 8, 1, 5);
		if (show_disks) {
			int i;
			b = tcat(b, mv_to(mem_y, divider), Symbols_div_up, mv_to(mem_y + mem_height - 1, divider), Symbols_div_down, theme_c("div_line"), (char *)0);
			for (i = 1; i < mem_height - 1; i++) b = tcat(b, mv_to(mem_y + i, divider), Symbols_v_line, (char *)0);
		}
		sset(&mem_box, b);
	}

	if (net_shown) {
		char *b;
		net_width = (int)round((double)term_width * (proc_shown ? net_width_p : 100) / 100);
		net_height = term_height - cpu_height - mem_height;
		net_x = (proc_left && proc_shown) ? term_width - net_width + 1 : 1;
		if (mem_below_net && mem_shown) net_y = cpu_bottom ? 1 : cpu_height + 1;
		else net_y = term_height - net_height + 1 - (cpu_bottom ? cpu_height : 0);
		net_b_width = net_width > 45 ? 27 : 19;
		net_b_height = net_height > 10 ? 9 : net_height - 2;
		net_b_x = net_x + net_width - net_b_width - 1;
		net_b_y = net_y + ((net_height - 2) / 2) - net_b_height / 2 + 1;
		d_graph_height = (int)round((double)(net_height - 2) / 2);
		u_graph_height = net_height - 2 - d_graph_height;
		b = draw_createBox(net_x, net_y, net_width, net_height, theme_c("net_box"), 1, "net", "", 3);
		if (cfg_getB("swap_upload_download")) b = tcat(b, draw_createBox(net_b_x, net_b_y, net_b_width, net_b_height, "", 0, "upload", "download", 0), (char *)0);
		else b = tcat(b, draw_createBox(net_b_x, net_b_y, net_b_width, net_b_height, "", 0, "download", "upload", 0), (char *)0);
		sset(&net_box, b);
	}

	if (proc_shown) {
		proc_width = term_width - (mem_shown ? mem_width : (net_shown ? net_width : 0));
		proc_height = term_height - cpu_height;
		proc_x = proc_left ? 1 : term_width - proc_width + 1;
		proc_y = (cpu_bottom && cpu_shown) ? 1 : cpu_height + 1;
		/* vmtop: the machines above the tasks, in the proc box's column */
		sset(&vm_box, "");
		vm_height = 0;
		if (vm_mode && vm_shown) {
			vm_height = mini(vm_nrows + 3, proc_height / 2);
			if (vm_height < 4) vm_height = 0;
			else {
				vm_x = proc_x; vm_y = proc_y; vm_width = proc_width;
				proc_y += vm_height; proc_height -= vm_height;
				vm_redraw = 1;
				sset(&vm_box, draw_createBox(vm_x, vm_y, vm_width, vm_height, theme_c("proc_box"), 1, "machines", "", 5));
			}
		}
		proc_select_max = proc_height - 3;
		sset(&proc_box, draw_createBox(proc_x, proc_y, proc_width, proc_height, theme_c("proc_box"), 1, "proc", "", 4));
	}
	(void)mem_height_p; (void)proc_width_p; (void)proc_height_p; (void)disks_io_half; (void)cpu_width_p;
}

/* ---- Input::mouse_mappings ---- */
Map input_mouse_mappings;

void mouse_map(const char *name, int line, int col, int height, int width) {
	MapE *e = map_add(&input_mouse_mappings, name);
	Mouse_loc *m = e->val;
	if (!m) e->val = m = xmalloc((int)sizeof(Mouse_loc));
	m->line = line; m->col = col; m->height = height; m->width = width;
}

void mouse_unmap(const char *name) {
	MapE *e = map_find(&input_mouse_mappings, name);
	if (e) { free(e->val); map_del(&input_mouse_mappings, name); }
}
