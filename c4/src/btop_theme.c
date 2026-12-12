/* btop_theme.c -- btop's src/btop_theme.cpp in C.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0 */
#include "btop.h"
#include <math.h>
#include <ctype.h>
#include <dirent.h>
#include <unistd.h>

char *theme_dir, *theme_user_dir, *theme_custom_dir;
VecS theme_themes;

/* colors: name -> kept escape (val); rgbs: name -> int[3] (val);
   gradients: name -> 101 kept escapes (val) */
static Map colors, rgbs, gradients;

static const char *Default_theme[][2] = {
	{ "main_bg", "#00" }, { "main_fg", "#cc" }, { "title", "#ee" }, { "hi_fg", "#b54040" },
	{ "selected_bg", "#6a2f2f" }, { "selected_fg", "#ee" }, { "inactive_fg", "#40" },
	{ "graph_text", "#60" }, { "meter_bg", "#40" }, { "proc_misc", "#0de756" },
	{ "cpu_box", "#556d59" }, { "mem_box", "#6c6c4b" }, { "net_box", "#5c588d" },
	{ "proc_box", "#805252" }, { "div_line", "#30" }, { "temp_start", "#4897d4" },
	{ "temp_mid", "#5474e8" }, { "temp_end", "#ff40b6" }, { "cpu_start", "#77ca9b" },
	{ "cpu_mid", "#cbc06c" }, { "cpu_end", "#dc4c4c" }, { "free_start", "#384f21" },
	{ "free_mid", "#b5e685" }, { "free_end", "#dcff85" }, { "cached_start", "#163350" },
	{ "cached_mid", "#74e6fc" }, { "cached_end", "#26c5ff" }, { "available_start", "#4e3f0e" },
	{ "available_mid", "#ffd77a" }, { "available_end", "#ffb814" }, { "used_start", "#592b26" },
	{ "used_mid", "#d9626d" }, { "used_end", "#ff4769" }, { "download_start", "#291f75" },
	{ "download_mid", "#4f43a3" }, { "download_end", "#b0a9de" }, { "upload_start", "#620665" },
	{ "upload_mid", "#7d4180" }, { "upload_end", "#dcafde" }, { "process_start", "#80d0a3" },
	{ "process_mid", "#dcd179" }, { "process_end", "#d45454" }, { "proc_pause_bg", "#b54040" },
	{ "proc_follow_bg", "#4040b5" }, { "proc_banner_bg", "#7b407b" }, { "proc_banner_fg", "#ee" },
	{ "followed_bg", "#4040b5" }, { "followed_fg", "#ee" },
	{ 0, 0 }
};

static const char *TTY_theme[][2] = {
	{ "main_bg", "\x1b[0;40m" }, { "main_fg", "\x1b[37m" }, { "title", "\x1b[97m" },
	{ "hi_fg", "\x1b[91m" }, { "selected_bg", "\x1b[41m" }, { "selected_fg", "\x1b[97m" },
	{ "inactive_fg", "\x1b[90m" }, { "graph_text", "\x1b[90m" }, { "meter_bg", "\x1b[90m" },
	{ "proc_misc", "\x1b[92m" }, { "cpu_box", "\x1b[32m" }, { "mem_box", "\x1b[33m" },
	{ "net_box", "\x1b[35m" }, { "proc_box", "\x1b[31m" }, { "div_line", "\x1b[90m" },
	{ "temp_start", "\x1b[94m" }, { "temp_mid", "\x1b[96m" }, { "temp_end", "\x1b[95m" },
	{ "cpu_start", "\x1b[92m" }, { "cpu_mid", "\x1b[93m" }, { "cpu_end", "\x1b[91m" },
	{ "free_start", "\x1b[32m" }, { "free_mid", "" }, { "free_end", "\x1b[92m" },
	{ "cached_start", "\x1b[36m" }, { "cached_mid", "" }, { "cached_end", "\x1b[96m" },
	{ "available_start", "\x1b[33m" }, { "available_mid", "" }, { "available_end", "\x1b[93m" },
	{ "used_start", "\x1b[31m" }, { "used_mid", "" }, { "used_end", "\x1b[91m" },
	{ "download_start", "\x1b[34m" }, { "download_mid", "" }, { "download_end", "\x1b[94m" },
	{ "upload_start", "\x1b[35m" }, { "upload_mid", "" }, { "upload_end", "\x1b[95m" },
	{ "process_start", "\x1b[32m" }, { "process_mid", "\x1b[33m" }, { "process_end", "\x1b[31m" },
	{ "proc_pause_bg", "\x1b[41m" }, { "proc_follow_bg", "\x1b[44m" }, { "proc_banner_bg", "\x1b[45m" },
	{ "proc_banner_fg", "\x1b[97m" }, { "followed_bg", "\x1b[44m" }, { "followed_fg", "\x1b[97m" },
	{ 0, 0 }
};

static int is_default_name(const char *name) {
	int i;
	for (i = 0; Default_theme[i][0]; i++) if (seq(Default_theme[i][0], name)) return 1;
	return 0;
}

/* round() of the division, as btop's std::round on a double */
static int rdiv(int v, int d) { return (int)round((double)v / d); }

static int truecolor_to_256(int r, int g, int b) {
	int red = rdiv(r, 11);
	if (red == rdiv(g, 11) && red == rdiv(b, 11)) return 232 + red;
	return rdiv(r, 51) * 36 + rdiv(g, 51) * 6 + rdiv(b, 51) + 16;
}

static int hex2(const char *s) { char t[3]; t[0] = s[0]; t[1] = s[1]; t[2] = 0; return (int)strtol(t, 0, 16); }

char *theme_hex_to_color(const char *hexa, int t_to_256, const char *depth) {
	int n = (int)strlen(hexa), i;
	if (n > 1) {
		const char *h = hexa + 1;
		char *pre;
		for (i = 0; h[i]; i++) {
			if (!isxdigit((unsigned char)h[i])) {
				logger_error("Invalid hex value: %s", h);
				return ts("");
			}
		}
		pre = tcat(Fx_e, seq(depth, "fg") ? "38" : "48", ";", t_to_256 ? "5;" : "2;", (char *)0);
		if (n - 1 == 2) {
			int h_int = (int)strtol(h, 0, 16);
			if (t_to_256) return tf("%s%dm", pre, truecolor_to_256(h_int, h_int, h_int));
			return tf("%s%d;%d;%dm", pre, h_int, h_int, h_int);
		}
		else if (n - 1 == 6) {
			if (t_to_256) return tf("%s%dm", pre, truecolor_to_256(hex2(h), hex2(h + 2), hex2(h + 4)));
			return tf("%s%d;%d;%dm", pre, hex2(h), hex2(h + 2), hex2(h + 4));
		}
		else logger_error("Invalid size of hex value: %s", h);
	}
	else logger_error("Hex value missing: %s", hexa);
	return ts("");
}

char *theme_dec_to_color(int r, int g, int b, int t_to_256, const char *depth) {
	char *pre = tcat(Fx_e, seq(depth, "fg") ? "38" : "48", ";", t_to_256 ? "5;" : "2;", (char *)0);
	r = clampi(r, 0, 255);
	g = clampi(g, 0, 255);
	b = clampi(b, 0, 255);
	if (t_to_256) return tf("%s%dm", pre, truecolor_to_256(r, g, b));
	return tf("%s%d;%d;%dm", pre, r, g, b);
}

static void hex_to_dec(const char *hexa, int *out) {
	int n = (int)strlen(hexa), i;
	out[0] = out[1] = out[2] = -1;
	if (n > 1) {
		const char *h = hexa + 1;
		for (i = 0; h[i]; i++) if (!isxdigit((unsigned char)h[i])) return;
		if (n - 1 == 2) { out[0] = out[1] = out[2] = (int)strtol(h, 0, 16); }
		else if (n - 1 == 6) { out[0] = hex2(h); out[1] = hex2(h + 2); out[2] = hex2(h + 4); }
	}
}

static void free_grad(void *p) {
	char **g = p;
	int i;
	for (i = 0; i < 101; i++) free(g[i]);
	free(g);
}

static void set_color(const char *name, const char *esc) {
	MapE *e = map_add(&colors, name);
	sset((char **)&e->val, esc);
}

static int *rgb_of(const char *name) {
	MapE *e = map_add(&rgbs, name);
	if (!e->val) {
		/* as rgbs[name] makes one: {0, 0, 0} */
		e->val = xmalloc(3 * (int)sizeof(int));
	}
	return e->val;
}

static void set_rgb(const char *name, int r, int g, int b) {
	int *v = rgb_of(name);
	v[0] = r; v[1] = g; v[2] = b;
}

/* theme: name -> value pairs (a Map of kept strings) */
static void generateColors(Map *source) {
	int t_to_256 = cfg_getB("lowcolor"), i;
	map_clear(&colors, free);
	map_clear(&rgbs, free);
	for (i = 0; Default_theme[i][0]; i++) {
		const char *name = Default_theme[i][0], *color = Default_theme[i][1];
		const char *depth = (sends(name, "bg") && !seq(name, "meter_bg")) ? "bg" : "fg";
		MapE *s;
		if (seq(name, "main_bg") && !cfg_getB("theme_background")) {
			set_color(name, "\x1b[49m");
			set_rgb(name, -1, -1, -1);
			continue;
		}
		s = map_find(source, name);
		if (s) {
			const char *v = s->val;
			if (seq(name, "main_bg") && !*v) {
				set_color(name, "\x1b[49m");
				set_rgb(name, -1, -1, -1);
				continue;
			}
			else if (!*v && (sends(name, "_mid") || sends(name, "_end"))) {
				set_color(name, "");
				set_rgb(name, -1, -1, -1);
				continue;
			}
			else if (v[0] == '#') {
				int d[3];
				set_color(name, theme_hex_to_color(v, t_to_256, depth));
				hex_to_dec(v, d);
				set_rgb(name, d[0], d[1], d[2]);
			}
			else if (*v) {
				VecS t_rgb = ssplit(v, ' ');
				if (t_rgb.n != 3) logger_error("Invalid RGB decimal value: \"%s\"", v);
				else {
					set_color(name, theme_dec_to_color(stoi_(t_rgb.a[0]), stoi_(t_rgb.a[1]), stoi_(t_rgb.a[2]), t_to_256, depth));
					set_rgb(name, stoi_(t_rgb.a[0]), stoi_(t_rgb.a[1]), stoi_(t_rgb.a[2]));
				}
				vfree(t_rgb);
			}
		}
		if (!map_has(&colors, name) && !is_in(name, "meter_bg", "process_start", "process_mid", "process_end", "graph_text", (char *)0)) {
			int d[3];
			logger_debug("Missing color value for \"%s\". Using value from default.", name);
			set_color(name, theme_hex_to_color(color, t_to_256, depth));
			hex_to_dec(color, d);
			set_rgb(name, d[0], d[1], d[2]);
		}
	}
	if (!map_has(&colors, "meter_bg")) {
		int *s = rgb_of("inactive_fg");
		set_color("meter_bg", map_get(&colors, "inactive_fg"));
		set_rgb("meter_bg", s[0], s[1], s[2]);
	}
	if (!map_has(&colors, "process_start")) {
		static const char *p[3] = { "process_start", "process_mid", "process_end" };
		static const char *c[3] = { "cpu_start", "cpu_mid", "cpu_end" };
		for (i = 0; i < 3; i++) {
			int *s = rgb_of(c[i]);
			set_color(p[i], map_get(&colors, c[i]));
			set_rgb(p[i], s[0], s[1], s[2]);
		}
	}
	if (!map_has(&colors, "graph_text")) {
		int *s = rgb_of("inactive_fg");
		set_color("graph_text", map_get(&colors, "inactive_fg"));
		set_rgb("graph_text", s[0], s[1], s[2]);
	}
}

static void put_gradient(const char *name, char **g) {
	MapE *e = map_add(&gradients, name);
	if (e->val) free_grad(e->val);
	e->val = g;
}

static void generateGradients(void) {
	int t_to_256 = cfg_getB("lowcolor");
	MapE *e;
	map_clear(&gradients, free_grad);
	/* rgbs.insert: only the names not there yet. main_fg, inactive_fg and
	   process_start always are by now. */
	{
		static const char *nm[6] = { "proc_start", "proc_mid", "proc_end", "proc_color_start", "proc_color_mid", "proc_color_end" };
		static const char *src[6] = { "main_fg", 0, "inactive_fg", "inactive_fg", 0, "process_start" };
		int i;
		int vals[6][3];
		for (i = 0; i < 6; i++) {
			if (src[i]) { int *s = rgb_of(src[i]); vals[i][0] = s[0]; vals[i][1] = s[1]; vals[i][2] = s[2]; }
			else vals[i][0] = vals[i][1] = vals[i][2] = -1;
		}
		for (i = 0; i < 6; i++) if (!map_has(&rgbs, nm[i])) set_rgb(nm[i], vals[i][0], vals[i][1], vals[i][2]);
	}
	MAP_EACH(&rgbs, e) {
		char *color_name;
		const int *in[3];
		static int out[101][3];
		char **grad;
		int i, rgb;
		if (!sends(e->key, "_start")) continue;
		color_name = rtrim(e->key, "_start");
		in[0] = e->val;
		in[1] = rgb_of(tcat(color_name, "_mid", (char *)0));   /* rgbs[] makes a {0,0,0} when missing */
		in[2] = rgb_of(tcat(color_name, "_end", (char *)0));
		out[0][0] = -1;
		if (in[2][0] >= 0) {
			int current_range = in[1][0] >= 0 ? 50 : 100;
			for (rgb = 0; rgb < 3; rgb++) {
				int start = 0, offset = 0, end = current_range == 50 ? 1 : 2;
				for (i = 0; i < 101; i++) {
					out[i][rgb] = in[start][rgb] + (i - offset) * (in[end][rgb] - in[start][rgb]) / current_range;
					if (i == current_range) { ++start; ++end; offset = 50; }
				}
			}
		}
		grad = xmalloc(101 * (int)sizeof(char *));
		if (out[0][0] != -1) {
			for (i = 0; i < 101; i++) grad[i] = xstrdup(theme_dec_to_color(out[i][0], out[i][1], out[i][2], t_to_256, "fg"));
		}
		else {
			const char *c = map_get(&colors, e->key);
			for (i = 0; i < 101; i++) grad[i] = xstrdup(c ? c : "");
		}
		put_gradient(color_name, grad);
	}
}

static void generateTTYColors(void) {
	MapE *e;
	int i;
	map_clear(&rgbs, free);
	map_clear(&gradients, free_grad);
	map_clear(&colors, free);
	for (i = 0; TTY_theme[i][0]; i++) set_color(TTY_theme[i][0], TTY_theme[i][1]);
	if (!cfg_getB("theme_background")) set_color("main_bg", "\x1b[49m");
	MAP_EACH(&colors, e) {
		char *base_name, **grad;
		const char *section = "_start";
		int split;
		if (!sends(e->key, "_start")) continue;
		base_name = rtrim(e->key, "_start");
		split = !*(char *)map_get(&colors, tcat(base_name, "_mid", (char *)0)) ? 50 : 33;
		grad = xmalloc(101 * (int)sizeof(char *));
		for (i = 0; i < 101; i++) {
			grad[i] = xstrdup(map_get(&colors, tcat(base_name, section, (char *)0)));
			if (i == split) {
				section = split == 33 ? "_mid" : "_end";
				split *= 2;
			}
		}
		put_gradient(base_name, grad);
	}
}

/* A .theme file: lines `theme[name]="value"`, # comments. btop reads it
   with ignore/getline on a stream; this reads it the same way. */
static void loadFile(const char *filename, Map *out) {
	FILE *f;
	int c;
	if (!file_exists(filename) || !(f = fopen(filename, "r"))) {
		int i;
		for (i = 0; Default_theme[i][0]; i++) sset((char **)&map_add(out, Default_theme[i][0])->val, Default_theme[i][1]);
		return;
	}
	logger_debug("Loading theme file: %s", filename);
	for (;;) {
		Buf name, value;
		c = fgetc(f);
		if (c == EOF) break;
		if (c == '#') {
			while ((c = fgetc(f)) != EOF && c != '\n');
			continue;
		}
		while (c != EOF && c != '[') c = fgetc(f);
		if (c == EOF) break;
		memset(&name, 0, sizeof name);
		memset(&value, 0, sizeof value);
		while ((c = fgetc(f)) != EOF && c != ']') b_addc(&name, c);
		if (!is_default_name(b_str(&name))) {
			while (c != EOF && c != '\n') c = fgetc(f);
			b_free(&name);
			if (c == EOF) break;
			continue;
		}
		while ((c = fgetc(f)) != EOF && c != '=');
		do c = fgetc(f); while (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f');
		if (c == EOF) { b_free(&name); break; }
		if (c == '"') {
			while ((c = fgetc(f)) != EOF && c != '"') b_addc(&value, c);
			while (c != EOF && c != '\n') c = fgetc(f);
		}
		else {
			while (c != EOF && c != '\n') { b_addc(&value, c); c = fgetc(f); }
		}
		sset((char **)&map_add(out, b_str(&name))->val, b_str(&value));
		b_free(&name);
		b_free(&value);
		if (c == EOF) break;
	}
	fclose(f);
}

static const char *path_filename(const char *p) {
	const char *s = strrchr(p, '/');
	return s ? s + 1 : p;
}

static char *path_stem(const char *p) {
	const char *f = path_filename(p);
	const char *dot = strrchr(f, '.');
	if (!dot || dot == f || seq(f, "..")) return ts(f);
	return tsn(f, (int)(dot - f));
}

static int name_less(const char *a, const char *b) { return strcmp(path_filename(a), path_filename(b)) < 0; }

void theme_updateThemes(void) {
	const char *dirs[3];
	int d, i, j;
	vs_freeall(&theme_themes);
	vpush(theme_themes, xstrdup("Default"));
	vpush(theme_themes, xstrdup("TTY"));
	dirs[0] = theme_custom_dir; dirs[1] = theme_user_dir; dirs[2] = theme_dir;
	for (d = 0; d < 3; d++) {
		DIR *dp;
		struct dirent *de;
		if (!dirs[d] || !*dirs[d] || !(dp = opendir(dirs[d]))) continue;
		/* directory_iterator's order is the file system's; sorted below */
		while ((de = readdir(dp))) {
			char *path;
			if (!sends(de->d_name, ".theme") || seq(de->d_name, ".theme")) continue;
			path = tcat(dirs[d], sends(dirs[d], "/") ? "" : "/", de->d_name, (char *)0);
			if (access(path, R_OK) != -1 && !vs_contains(&theme_themes, path)) vpush(theme_themes, xstrdup(path));
		}
		closedir(dp);
	}
	/* stable sort of [2, end) by file name */
	for (i = 3; i < theme_themes.n; i++) {
		char *v = theme_themes.a[i];
		for (j = i; j > 2 && name_less(v, theme_themes.a[j - 1]); j--) theme_themes.a[j] = theme_themes.a[j - 1];
		theme_themes.a[j] = v;
	}
}

void theme_setTheme(void) {
	const char *theme = cfg_getS("color_theme");
	const char *theme_path = 0;
	int i;
	for (i = 0; i < theme_themes.n; i++) {
		const char *p = theme_themes.a[i];
		if (seq(p, theme) || seq(path_filename(p), theme) || seq(path_stem(p), theme)
			|| (theme[0] == '/' && seq(path_filename(theme), path_filename(p)))) {
			theme_path = p;
			break;
		}
	}
	if (seq(theme, "TTY") || cfg_getB("tty_mode")) generateTTYColors();
	else {
		Map src;
		memset(&src, 0, sizeof src);
		if (seq(theme, "Default") || !theme_path) {
			for (i = 0; Default_theme[i][0]; i++) sset((char **)&map_add(&src, Default_theme[i][0])->val, Default_theme[i][1]);
		}
		else loadFile(theme_path, &src);
		generateColors(&src);
		map_clear(&src, free);
		generateGradients();
	}
	sset(&term_fg, theme_c("main_fg"));
	sset(&term_bg, theme_c("main_bg"));
	{
		char *r = tcat(Fx_reset_base, term_fg, term_bg, (char *)0);
		sset(&Fx_reset, r);
	}
}

const char *theme_c(const char *name) {
	const char *v = map_get(&colors, name);
	if (!v) {
		logger_error("Theme::c: no color %s", name);
		return "";
	}
	return v;
}

const char **theme_g(const char *name) {
	static const char *empty[101];
	char **g = map_get(&gradients, name);
	if (!g) {
		int i;
		for (i = 0; i < 101; i++) empty[i] = "";
		logger_error("Theme::g: no gradient %s", name);
		return empty;
	}
	return (const char **)g;
}

const int *theme_dec(const char *name) {
	static const int none[3] = { -1, -1, -1 };
	int *v = map_get(&rgbs, name);
	return v ? v : none;
}

int theme_has_gradient(const char *name) { return map_has(&gradients, name); }
