/* btop_menu.c -- btop's src/btop_menu.cpp in C. Its tables (signal names,
   the main menu's lettering, the help text, the options' pages) are made
   from btop_menu.cpp by tools/gen_menu_tables.py, as menu_tables.c.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0 */
#include "btop.h"
#include <math.h>
#include <errno.h>
#include <signal.h>

extern const char *menu_P_Signals[32];
extern const char *menu_normal_[3][3];
extern const char *menu_selected_[3][3];
extern const int menu_width_[3];
extern const char *help_text_[][2];
extern const char ***menu_categories[];

int menu_active;
static char *bg;
int menu_redraw = 1;
static int currentMenu = -1;
int menu_signalToSend;
static int signalKillRet;
Map menu_mouse_mappings;
static int menuMask;            /* bitset<8> */

static int bg_empty(void) { return !bg || !*bg; }

/* ---- msgBox ---- */
enum { MB_OK, MB_YES_NO, MB_NO_YES };
enum { MB_Invalid, MB_Ok_Yes, MB_No_Esc, MB_Select };
typedef struct { char *box_contents, *button_left, *button_right; int height, width, boxtype, selected, x, y; } MsgBox;
static MsgBox messageBox;

static void menu_mouse(const char *name, int line, int col, int height, int width) {
	MapE *e = map_add(&menu_mouse_mappings, name);
	Mouse_loc *m = e->val;
	if (!m) e->val = m = xmalloc((int)sizeof(Mouse_loc));
	m->line = line; m->col = col; m->height = height; m->width = width;
}

static void menu_unmouse(const char *name) {
	MapE *e = map_find(&menu_mouse_mappings, name);
	if (e) { free(e->val); map_del(&menu_mouse_mappings, name); }
}

static void msgbox_init(MsgBox *m, int width, int boxtype, const char **content, int ncontent, const char *title) {
	int tty_mode = cfg_getB("tty_mode"), rounded = cfg_getB("rounded_corners"), i;
	const char *right_up = tty_mode || !rounded ? Symbols_right_up : Symbols_round_right_up;
	const char *left_up = tty_mode || !rounded ? Symbols_left_up : Symbols_round_left_up;
	const char *right_down = tty_mode || !rounded ? Symbols_right_down : Symbols_round_right_down;
	const char *left_down = tty_mode || !rounded ? Symbols_left_down : Symbols_round_left_down;
	Buf b;
	m->width = width;
	m->boxtype = boxtype;
	m->selected = 0;
	m->height = ncontent + 7;
	m->x = term_width / 2 - width / 2;
	m->y = term_height / 2 - m->height / 2;
	if (boxtype == 2) m->selected = 1;
	sset(&m->button_left, tcat(left_up, trep(Symbols_h_line, 6), mv_l(7), mv_d(2), left_down, trep(Symbols_h_line, 6), mv_l(7), mv_u(1), Symbols_v_line, (char *)0));
	sset(&m->button_right, tcat(Symbols_v_line, mv_l(7), mv_u(1), trep(Symbols_h_line, 6), right_up, mv_l(7), mv_d(2), trep(Symbols_h_line, 6), right_down, mv_u(2), (char *)0));
	memset(&b, 0, sizeof b);
	b_cat(&b, draw_createBox(m->x, m->y, width, m->height, theme_c("hi_fg"), 1, title, "", 0), mv_d(1), (char *)0);
	for (i = 0; i < ncontent; i++)
		b_cat(&b, Mv_save, mv_r(maxi(0, (width / 2) - ((int)strlen(fx_uncolor(content[i])) / 2) - 1)), content[i], Mv_restore, mv_d(1), (char *)0);
	sset(&m->box_contents, b_str(&b));
	b_free(&b);
}

static char *msgbox_str(MsgBox *m) {
	int pos = m->width / 2 - (m->boxtype == 0 ? 6 : 14);
	const char *first_color = m->selected == 0 ? theme_c("hi_fg") : theme_c("div_line");
	char *out = tcat(mv_d(1), mv_r(pos), Fx_b, first_color, m->button_left,
		m->selected == 0 ? theme_c("title") : tcat(theme_c("main_fg"), Fx_ub, (char *)0),
		m->boxtype == 0 ? "    Ok    " : "    Yes    ", first_color, m->button_right, (char *)0);
	menu_mouse("button1", m->y + m->height - 4, m->x + pos + 1, 3, 12 + (m->boxtype > 0 ? 1 : 0));
	if (m->boxtype > 0) {
		const char *second_color = m->selected == 1 ? theme_c("hi_fg") : theme_c("div_line");
		out = tcat(out, mv_r(2), second_color, m->button_left, m->selected == 1 ? theme_c("title") : tcat(theme_c("main_fg"), Fx_ub, (char *)0),
			"    No    ", second_color, m->button_right, (char *)0);
		menu_mouse("button2", m->y + m->height - 4, m->x + pos + 15 + (m->boxtype > 0 ? 1 : 0), 3, 12);
	}
	return tcat(m->box_contents ? m->box_contents : "", out, Fx_reset, (char *)0);
}

static int msgbox_input(MsgBox *m, const char *key) {
	if (!*key) return MB_Invalid;
	if (is_in(key, "escape", "backspace", "q", (char *)0) || seq(key, "button2")) return MB_No_Esc;
	else if (seq(key, "button1") || (m->boxtype == 0 && seq(tupper(key), "O"))) return MB_Ok_Yes;
	else if (is_in(key, "enter", "space", (char *)0)) return m->selected + 1;
	else if (m->boxtype == 0) return MB_Invalid;
	else if (seq(tupper(key), "Y")) return MB_Ok_Yes;
	else if (seq(tupper(key), "N")) return MB_No_Esc;
	else if (is_in(key, "right", "tab", (char *)0)) { if (++m->selected > 1) m->selected = 0; return MB_Select; }
	else if (is_in(key, "left", "shift_tab", (char *)0)) { if (--m->selected < 0) m->selected = 1; return MB_Select; }
	return MB_Invalid;
}

static void msgbox_clear(MsgBox *m) {
	sset(&m->box_contents, "");
	sset(&m->button_left, "");
	sset(&m->button_right, "");
	menu_unmouse("button1");
	menu_unmouse("button2");
}

enum { NoChange, Changed, Closed, Switch };

static int signal_pid(void) {
	return cfg_getB("show_detailed") && cfg_getI("selected_pid") == 0 ? cfg_getI("detailed_pid") : cfg_getI("selected_pid");
}

static const char *pid_name(int pid) {
	return pid == cfg_getI("detailed_pid") ? (proc_detailed.entry.name ? proc_detailed.entry.name : "") : cfg_getS("selected_name");
}

static int signalChoose(const char *key) {
	static int s_pid = -1, have_pid, x, y, selected_signal = -1;
	int retval = Changed;
	if (!have_pid) { s_pid = signal_pid(); have_pid = 1; }
	if (bg_empty()) selected_signal = -1;
	if (menu_redraw) {
		x = term_width / 2 - 40;
		y = term_height / 2 - 9;
		sset(&bg, tcat(draw_createBox(x + 2, y, 78, 19, theme_c("hi_fg"), 1, "signals", "", 0),
			mv_to(y + 2, x + 3), theme_c("title"), Fx_b,
			cjust(tcat("Send signal to PID ", titoa(s_pid), " (", uresize(pid_name(s_pid), 30, 0), ")", (char *)0), 76, 0, 0, 1), (char *)0));
	}
	else if (is_in(key, "escape", "q", (char *)0)) goto MenuClosing;
	else if (sstarts(key, "button_")) {
		int new_select = atoi(key + 7);
		if (new_select == selected_signal) goto ChooseEntering;
		else selected_signal = new_select;
	}
	else if (is_in(key, "enter", "space", (char *)0) && selected_signal >= 0) {
ChooseEntering:
		signalKillRet = 0;
		if (s_pid < 1) { signalKillRet = ESRCH; menuMask |= 1 << MENU_SIGNALRETURN; }
		else if (kill(s_pid, selected_signal) != 0) { signalKillRet = errno; menuMask |= 1 << MENU_SIGNALRETURN; }
		goto MenuClosing;
	}
	else if (strlen(key) == 1 && key[0] >= '0' && key[0] <= '9' && selected_signal < 10) {
		selected_signal = mini(atoi(selected_signal < 1 ? key : tcat(titoa(selected_signal), key, (char *)0)), 64);
	}
	else if (seq(key, "backspace") && selected_signal != -1) selected_signal = selected_signal < 10 ? -1 : selected_signal / 10;
	else if (is_in(key, "up", "k", (char *)0) && selected_signal != 16) {
		if (selected_signal == 1) selected_signal = 31;
		else if (selected_signal < 6) selected_signal += 25;
		else {
			int offset = selected_signal > 16;
			selected_signal -= 5;
			if (selected_signal <= 16 && offset) selected_signal--;
		}
	}
	else if (is_in(key, "down", "j", (char *)0)) {
		if (selected_signal == 31) selected_signal = 1;
		else if (selected_signal < 1 || selected_signal == 16) selected_signal = 1;
		else if (selected_signal > 26) selected_signal -= 25;
		else {
			int offset = selected_signal < 16;
			selected_signal += 5;
			if (selected_signal >= 16 && offset) selected_signal++;
			if (selected_signal > 31) selected_signal = 31;
		}
	}
	else if (is_in(key, "left", "h", (char *)0) && selected_signal > 0 && selected_signal != 16) {
		if (--selected_signal < 1) selected_signal = 31;
		else if (selected_signal == 16) selected_signal--;
	}
	else if (is_in(key, "right", "l", (char *)0) && selected_signal <= 31 && selected_signal != 16) {
		if (++selected_signal > 31) selected_signal = 1;
		else if (selected_signal == 16) selected_signal++;
	}
	else retval = NoChange;

	if (retval == Changed) {
		int cy = y + 4, cx = x + 4, count, i = 0;
		Buf out;
		memset(&out, 0, sizeof out);
		b_cat(&out, bg, mv_to(cy++, x + 3), theme_c("main_fg"), Fx_ub, rjust("Enter signal number: ", 48, 0, 0, 1), theme_c("hi_fg"),
			selected_signal >= 0 ? titoa(selected_signal) : "", theme_c("main_fg"), Fx_bl, "\xe2\x96\x88", Fx_ubl, (char *)0);
		for (count = 0; count < 32; count++) {
			const char *sig = menu_P_Signals[count];
			if (count == 0 || count == 16) continue;
			if (i++ % 5 == 0) { ++cy; cx = x + 4; }
			b_add(&out, mv_to(cy, cx));
			if (count == selected_signal)
				b_cat(&out, theme_c("selected_bg"), theme_c("selected_fg"), Fx_b, ljust(titoa(count), 3, 0, 0, 1),
					ljust(tcat("(", sig, ")", (char *)0), 12, 0, 0, 1), Fx_reset, (char *)0);
			else
				b_cat(&out, theme_c("hi_fg"), ljust(titoa(count), 3, 0, 0, 1), theme_c("main_fg"), ljust(tcat("(", sig, ")", (char *)0), 12, 0, 0, 1), (char *)0);
			if (menu_redraw) menu_mouse(tcat("button_", titoa(count), (char *)0), cy, cx, 1, 15);
			cx += 15;
		}
		cy++;
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("\xe2\x86\x91 \xe2\x86\x93 \xe2\x86\x90 \xe2\x86\x92", 33, 1, 0, 1), theme_c("main_fg"), Fx_ub, " | To choose signal.", (char *)0);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("0-9", 33, 0, 0, 1), theme_c("main_fg"), Fx_ub, " | Enter manually.", (char *)0);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("ENTER", 33, 0, 0, 1), theme_c("main_fg"), Fx_ub, " | To send signal.", (char *)0);
		menu_mouse("enter", cy, x, 1, 73);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("ESC or \"q\"", 33, 0, 0, 1), theme_c("main_fg"), Fx_ub, " | To abort.", (char *)0);
		menu_mouse("escape", cy, x, 1, 73);
		b_add(&out, Fx_reset);
		sset(&global_overlay, b_str(&out));
		b_free(&out);
	}
	return menu_redraw ? Changed : retval;
MenuClosing:
	have_pid = 0;
	return Closed;
}

static int sizeError(const char *key) {
	int ret;
	if (menu_redraw) {
		const char *cont[3];
		cont[0] = tcat(Fx_b, theme_g("used")[100], "Error:", theme_c("main_fg"), Fx_ub, (char *)0);
		cont[1] = tcat("Terminal size too small to", Fx_reset, (char *)0);
		cont[2] = tcat("display menu or box!", Fx_reset, (char *)0);
		msgbox_init(&messageBox, 45, 0, cont, 3, "error");
		sset(&global_overlay, msgbox_str(&messageBox));
	}
	ret = msgbox_input(&messageBox, key);
	if (ret == MB_Ok_Yes || ret == MB_No_Esc) { msgbox_clear(&messageBox); return Closed; }
	else if (menu_redraw) return Changed;
	return NoChange;
}

static int signalSend(const char *key) {
	static int s_pid, have_pid;
	int ret;
	if (!have_pid) { s_pid = signal_pid(); have_pid = 1; }
	if (menu_redraw) {
		const char *cont[2];
		const char *p_name = pid_name(s_pid);
		cont[0] = tcat(Fx_b, theme_c("main_fg"), "Send signal: ", Fx_ub, theme_c("hi_fg"), titoa(menu_signalToSend),
			menu_signalToSend > 0 && menu_signalToSend <= 32 ? tcat(theme_c("main_fg"), " (", menu_P_Signals[menu_signalToSend < 32 ? menu_signalToSend : 31], ")", (char *)0) : "", (char *)0);
		cont[1] = tcat(Fx_b, theme_c("main_fg"), "To PID: ", Fx_ub, theme_c("hi_fg"), titoa(s_pid), theme_c("main_fg"), " (",
			uresize(p_name, 16, 0), ")", Fx_reset, (char *)0);
		msgbox_init(&messageBox, 50, 1, cont, 2,
			menu_signalToSend > 1 && menu_signalToSend <= 32 && menu_signalToSend != 17 ? menu_P_Signals[menu_signalToSend < 32 ? menu_signalToSend : 31] : "signal");
		sset(&global_overlay, msgbox_str(&messageBox));
	}
	ret = msgbox_input(&messageBox, key);
	if (ret == MB_Ok_Yes) {
		signalKillRet = 0;
		if (kill(s_pid, menu_signalToSend) != 0) { signalKillRet = errno; menuMask |= 1 << MENU_SIGNALRETURN; }
		msgbox_clear(&messageBox);
		goto MenuClosing;
	}
	else if (ret == MB_No_Esc) { msgbox_clear(&messageBox); goto MenuClosing; }
	else if (ret == MB_Select) { sset(&global_overlay, msgbox_str(&messageBox)); return Changed; }
	else if (menu_redraw) return Changed;
	return NoChange;
MenuClosing:
	have_pid = 0;
	return Closed;
}

static int signalReturn(const char *key) {
	int ret;
	if (menu_redraw) {
		const char *cont[2];
		cont[0] = tcat(Fx_b, theme_g("used")[100], "Failure:", theme_c("main_fg"), Fx_ub, (char *)0);
		if (signalKillRet == EINVAL) cont[1] = tcat("Unsupported signal!", Fx_reset, (char *)0);
		else if (signalKillRet == EPERM) cont[1] = tcat("Insufficient permissions to send signal!", Fx_reset, (char *)0);
		else if (signalKillRet == ESRCH) cont[1] = tcat("Process not found!", Fx_reset, (char *)0);
		else cont[1] = tcat("Unknown error! (errno: ", titoa(signalKillRet), ")", Fx_reset, (char *)0);
		msgbox_init(&messageBox, 50, 0, cont, 2, "error");
		sset(&global_overlay, msgbox_str(&messageBox));
	}
	ret = msgbox_input(&messageBox, key);
	if (ret == MB_Ok_Yes || ret == MB_No_Esc) { msgbox_clear(&messageBox); return Closed; }
	else if (menu_redraw) return Changed;
	return NoChange;
}

static int mainMenu(const char *key) {
	enum { Options, Help, Quit };
	static int y, selected;
	static char *colors_selected[3], *colors_normal[3];
	int tty_mode = cfg_getB("tty_mode"), retval = Changed;
	if (bg_empty()) selected = 0;
	if (menu_redraw) {
		y = term_height / 2 - 10;
		sset(&bg, draw_banner_gen(y, 0, 1, 0));
		if (!tty_mode) {
			sset(&colors_selected[0], theme_hex_to_color(global_banner_src[0][0], 0, "fg"));
			sset(&colors_selected[1], theme_hex_to_color(global_banner_src[2][0], 0, "fg"));
			sset(&colors_selected[2], theme_hex_to_color(global_banner_src[4][0], 0, "fg"));
			sset(&colors_normal[0], theme_hex_to_color("#CC", 0, "fg"));
			sset(&colors_normal[1], theme_hex_to_color("#AA", 0, "fg"));
			sset(&colors_normal[2], theme_hex_to_color("#80", 0, "fg"));
		}
	}
	else if (is_in(key, "escape", "q", "m", "mouse_click", (char *)0)) return Closed;
	else if (sstarts(key, "button_")) {
		int new_select = key[strlen(key) - 1] - '0';
		if (new_select == selected) goto MainEntering;
		else selected = new_select;
	}
	else if (is_in(key, "enter", "space", (char *)0)) {
MainEntering:
		switch (selected) {
		case Options: menuMask |= 1 << MENU_OPTIONS; currentMenu = MENU_OPTIONS; return Switch;
		case Help: menuMask |= 1 << MENU_HELP; currentMenu = MENU_HELP; return Switch;
		case Quit: clean_quit(0);
		}
	}
	else if (is_in(key, "down", "tab", "mouse_scroll_down", "j", (char *)0)) { if (++selected > 2) selected = 0; }
	else if (is_in(key, "up", "shift_tab", "mouse_scroll_up", "k", (char *)0)) { if (--selected < 0) selected = 2; }
	else retval = NoChange;

	if (retval == Changed) {
		Buf out;
		int cy = y + 7, i, ic;
		memset(&out, 0, sizeof out);
		b_cat(&out, bg, Fx_reset, Fx_b, (char *)0);
		for (i = 0; i < 3; i++) {
			const char **menu = (!tty_mode && i == selected) ? menu_selected_[i] : menu_normal_[i];
			char **colors = i == selected ? colors_selected : colors_normal;
			if (tty_mode) b_add(&out, i == selected ? theme_c("hi_fg") : theme_c("main_fg"));
			if (menu_redraw) menu_mouse(tcat("button_", titoa(i), (char *)0), cy, term_width / 2 - menu_width_[i] / 2, 3, menu_width_[i]);
			for (ic = 0; ic < 3; ic++)
				b_cat(&out, mv_to(cy++, term_width / 2 - menu_width_[i] / 2), tty_mode ? "" : (colors[ic] ? colors[ic] : ""), menu[ic], (char *)0);
		}
		b_add(&out, Fx_reset);
		sset(&global_overlay, b_str(&out));
		b_free(&out);
	}
	return menu_redraw ? Changed : retval;
}

/* the options a list is browsed for (optionsList) */
static int opt_list(const char *option, const char ***list, int *n) {
	static const char **tmp_list;
	static int tmp_cap;
	const char **l = 0;
	VecS *vs = 0;
	int i;
	if (seq(option, "color_theme")) vs = &theme_themes;
	else if (seq(option, "log_level")) l = logger_log_levels_list();
	else if (seq(option, "temp_scale")) l = cfg_temp_scales;
	else if (seq(option, "freq_mode")) l = cfg_freq_modes;
	else if (seq(option, "proc_sorting")) l = proc_sort_vector;
	else if (seq(option, "graph_symbol")) l = cfg_valid_graph_symbols;
	else if (is_in(option, "graph_symbol_cpu", "graph_symbol_mem", "graph_symbol_net", "graph_symbol_proc", (char *)0)) l = cfg_valid_graph_symbols_def;
	else if (is_in(option, "cpu_graph_upper", "cpu_graph_lower", (char *)0)) vs = &cpu_available_fields;
	else if (seq(option, "cpu_sensor")) vs = &cpu_available_sensors;
	else if (seq(option, "selected_battery")) vs = &cfg_available_batteries;
	else if (seq(option, "base_10_bitrate")) l = cfg_base_10_bitrate_values;
	else if (seq(option, "disable_presets")) l = cfg_disable_preset_options;
	else return 0;
	if (vs) {
		if (tmp_cap < vs->n + 1) { tmp_cap = vs->n + 1; tmp_list = xrealloc(tmp_list, tmp_cap * (int)sizeof(char *)); }
		for (i = 0; i < vs->n; i++) tmp_list[i] = vs->a[i];
		tmp_list[vs->n] = 0;
		l = tmp_list;
	}
	*list = l;
	for (*n = 0; l[*n]; (*n)++);
	return 1;
}

static const char *path_filename_(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static char *path_stem_(const char *p) {
	const char *f = path_filename_(p), *dot = strrchr(f, '.');
	if (!dot || dot == f || seq(f, "..")) return ts(f);
	return tsn(f, (int)(dot - f));
}

static int ncat_opts(int cat) { int n = 0; while (menu_categories[cat][n]) n++; return n; }
static int ncats(void) { int n = 0; while (menu_categories[n]) n++; return n; }

static int optionsMenu(const char *key) {
	enum { isBool = 1, isInt = 2, isString = 4, is2D = 8, isBrowsable = 16, isEditable = 32 };
	static int y, x, height, page, pages, selected, select_max, item_height, selected_cat, max_items, last_sel, editing;
	static TextEdit editor;
	static char *warnings;
	static int selPred;
	int tty_mode = cfg_getB("tty_mode"), vim_keys = cfg_getB("vim_keys"), retval = Changed, recollect = 0, screen_redraw = 0, theme_refresh = 0, i;
	if (max_items == 0) for (i = 0; menu_categories[i]; i++) if (ncat_opts(i) > max_items) max_items = ncat_opts(i);
	if (bg_empty()) {
		page = selected = selected_cat = last_sel = 0;
		menu_redraw = 1;
		theme_updateThemes();
	}
	if (!warnings) warnings = xstrdup("");
	if (menu_redraw) {
		Buf b;
		map_clear(&menu_mouse_mappings, free);
		selPred = 0;
		y = maxi(1, term_height / 2 - 3 - max_items);
		x = term_width / 2 - 39;
		height = mini(term_height - 7, max_items * 2 + 4);
		if (height % 2 != 0) height--;
		memset(&b, 0, sizeof b);
		b_cat(&b, draw_banner_gen(y, 0, 1, 0),
			draw_createBox(x, y + 6, 78, height, theme_c("hi_fg"), 1, tcat(theme_c("hi_fg"), "tab", theme_c("main_fg"), Symbols_right, (char *)0), "", 0),
			mv_to(y + 8, x), theme_c("hi_fg"), Symbols_div_left, theme_c("div_line"), trep(Symbols_h_line, 29),
			Symbols_div_up, trep(Symbols_h_line, 78 - 32), theme_c("hi_fg"), Symbols_div_right,
			mv_to(y + 6 + height - 1, x + 30), Symbols_div_down, theme_c("div_line"), (char *)0);
		for (i = 0; i < height - 4; i++) b_cat(&b, mv_to(y + 9 + i, x + 30), Symbols_v_line, (char *)0);
		sset(&bg, b_str(&b));
		b_free(&b);
	}
	else if (*warnings && *key) {
		int ret = msgbox_input(&messageBox, key);
		if (ret == MB_Ok_Yes || ret == MB_No_Esc) { sset(&warnings, ""); msgbox_clear(&messageBox); }
	}
	else if (editing && *key) {
		if (is_in(key, "escape", "mouse_click", (char *)0)) { textedit_clear(&editor); editing = 0; }
		else if (seq(key, "enter")) {
			const char *option = menu_categories[selected_cat][item_height * page + selected][0];
			if ((selPred & isString) && cfg_stringValid(option, editor.text)) {
				cfg_setS(option, editor.text);
				if (seq(option, "custom_cpu_name") || sstarts(option, "custom_gpu_name")) screen_redraw = 1;
				else if (is_in(option, "shown_boxes", "presets", (char *)0)) { screen_redraw = 1; cfg_current_preset = -1; }
				else if (seq(option, "clock_format")) { draw_update_clock(1); screen_redraw = 1; }
				else if (seq(option, "cpu_core_map")) cpu_update_core_mapping();
			}
			else if ((selPred & isInt) && cfg_intValid(option, editor.text)) cfg_setI(option, stoi_(editor.text));
			else sset(&warnings, cfg_validError);
			textedit_clear(&editor);
			editing = 0;
		}
		else if (!textedit_command(&editor, key)) retval = NoChange;
	}
	else if (seq(key, "mouse_click")) {
		int mouse_x = input_mouse_pos[0], mouse_y = input_mouse_pos[1];
		if (mouse_x < x || mouse_x > x + 80 || mouse_y < y + 6 || mouse_y > y + 6 + height) return Closed;
		else if (mouse_x < x + 30 && mouse_y > y + 8) {
			int m_select = (int)ceil((double)(mouse_y - y - 8) / 2) - 1;
			if (selected != m_select) selected = m_select;
			else if (selPred & isEditable) goto mouseEnter;
			else retval = NoChange;
		}
	}
	else if (is_in(key, "enter", "e", "E", (char *)0) && (selPred & isEditable)) {
		const char *option;
mouseEnter:
		option = menu_categories[selected_cat][item_height * page + selected][0];
		textedit_init(&editor, cfg_getAsString(option), (selPred & isInt) != 0);
		editing = 1;
		map_clear(&menu_mouse_mappings, free);
	}
	else if (is_in(key, "escape", "q", "o", "backspace", (char *)0)) return Closed;
	else if (is_in(key, "down", "mouse_scroll_down", (char *)0) || (vim_keys && seq(key, "j"))) {
		if (++selected > select_max || selected >= item_height) {
			if (page < pages - 1) page++;
			else if (pages > 1) page = 0;
			selected = 0;
		}
	}
	else if (is_in(key, "up", "mouse_scroll_up", (char *)0) || (vim_keys && seq(key, "k"))) {
		if (--selected < 0) {
			if (page > 0) page--;
			else if (pages > 1) page = pages - 1;
			selected = item_height - 1;
		}
	}
	else if (pages > 1 && seq(key, "page_down")) { if (++page >= pages) page = 0; selected = 0; last_sel = -1; }
	else if (pages > 1 && seq(key, "page_up")) { if (--page < 0) page = pages - 1; selected = 0; last_sel = -1; }
	else if (seq(key, "tab")) { if (++selected_cat >= ncats()) selected_cat = 0; page = selected = 0; }
	else if (seq(key, "shift_tab")) { if (--selected_cat < 0) selected_cat = ncats() - 1; page = selected = 0; }
	else if (is_in(key, "1", "2", "3", "4", "5", (char *)0) || sstarts(key, "select_cat_")) {
		selected_cat = key[strlen(key) - 1] - '0' - 1;
		page = selected = 0;
	}
	else if (is_in(key, "left", "right", (char *)0) || (vim_keys && is_in(key, "h", "l", (char *)0))) {
		const char *option = menu_categories[selected_cat][item_height * page + selected][0];
		if (selPred & isInt) {
			const int mod = seq(option, "update_ms") ? 100 : 1;
			long value = cfg_getI(option);
			if (seq(key, "right") || (vim_keys && seq(key, "l"))) value += mod;
			else value -= mod;
			if (cfg_intValid(option, titoa(value))) cfg_setI(option, (int)value);
			else sset(&warnings, cfg_validError);
		}
		else if (selPred & isBool) {
			cfg_flip(option);
			screen_redraw = 1;
			if (seq(option, "truecolor")) { theme_refresh = 1; cfg_flip("lowcolor"); }
			else if (seq(option, "force_tty") && !sstarts(term_current_tty ? term_current_tty : "", "/dev/tty")) {
				theme_refresh = 1;
				cfg_setB("tty_mode", cfg_getB("force_tty"));
			}
			else if (is_in(option, "rounded_corners", "theme_background", (char *)0)) theme_refresh = 1;
			else if (seq(option, "background_update")) runner_pause_output = 0;
			else if (seq(option, "base_10_sizes")) recollect = 1;
			else if (seq(option, "save_config_on_exit") && !cfg_getB("save_config_on_exit")) {
				const int old_write_new = cfg_write_new;
				cfg_write_new = 1;
				cfg_write();
				cfg_write_new = old_write_new;
			}
			else if (seq(option, "disable_mouse")) {
				fputs(!cfg_getB("disable_mouse") ? term_mouse_on : term_mouse_off, stdout);
				fflush(stdout);
			}
		}
		else if (selPred & isBrowsable) {
			const char **optList;
			int n, idx = -1;
			opt_list(option, &optList, &n);
			if (seq(option, "color_theme")) {
				const char *current_theme = cfg_getS(option);
				for (idx = 0; idx < n; idx++) if (seq(optList[idx], current_theme) || seq(path_filename_(optList[idx]), current_theme)) break;
			}
			else {
				for (idx = 0; idx < n; idx++) if (seq(optList[idx], cfg_getS(option))) break;
			}
			if ((seq(key, "right") || (vim_keys && seq(key, "l"))) && ++idx >= n) idx = 0;
			else if ((seq(key, "left") || (vim_keys && seq(key, "h"))) && --idx < 0) idx = n - 1;
			if (seq(option, "color_theme")) {
				const char *theme_path = optList[idx], *theme_filename = path_filename_(theme_path);
				int k;
				for (k = 0; k < n; k++) if (seq(path_filename_(optList[k]), theme_filename)) break;
				if (k < n && seq(optList[k], optList[idx])) cfg_setS(option, theme_filename);
				else cfg_setS(option, theme_path);
				theme_refresh = 1;
			}
			else {
				cfg_setS(option, optList[idx]);
				if (seq(option, "log_level")) {
					logger_set_log_level_s(optList[idx]);
					logger_info("Logger set to %s", optList[idx]);
				}
				else if (seq(option, "base_10_bitrate")) recollect = 1;
				else if (is_in(option, "proc_sorting", "cpu_sensor", "show_gpu_info", (char *)0) || sstarts(option, "graph_symbol") || sstarts(option, "cpu_graph_"))
					screen_redraw = 1;
				else if (seq(option, "disable_presets") && !seq(optList[idx], "Off")) cfg_current_preset = -1;
			}
		}
		else retval = NoChange;
	}
	else retval = NoChange;

	if (retval == Changed) {
		Buf out;
		const char *selOption;
		static const char *cats[] = { "general", "cpu", "mem", "net", "proc" };
		int cy, c, n_in_cat;
		cfg_unlock();
		memset(&out, 0, sizeof out);
		b_add(&out, bg);
		n_in_cat = ncat_opts(selected_cat);
		item_height = mini(n_in_cat, (int)floor((double)(height - 4) / 2));
		pages = (int)ceil((double)n_in_cat / item_height);
		if (page > pages - 1) page = pages - 1;
		select_max = mini(item_height - 1, n_in_cat - 1 - item_height * page);
		if (selected > select_max) selected = select_max;
		selPred = 0;
		last_sel = (selected_cat << 8) + selected;
		selOption = menu_categories[selected_cat][item_height * page + selected][0];
		if (cfg_isint_key(selOption)) selPred |= isInt;
		else if (cfg_isbool_key(selOption)) selPred |= isBool;
		else selPred |= isString;
		if (!(selPred & isString)) selPred |= is2D;
		else {
			const char **l;
			int ln;
			if (opt_list(selOption, &l, &ln)) selPred |= isBrowsable;
		}
		if (!(selPred & isBrowsable) && ((selPred & isString) || (selPred & isInt))) selPred |= isEditable;

		b_add(&out, mv_to(y + 7, x + 4));
		for (i = 0; i < 5; i++) {
			char *button_name = tcat("select_cat_", titoa(i + 1), (char *)0);
			b_cat(&out, Fx_b, i == selected_cat
				? tcat(theme_c("hi_fg"), "[", theme_c("title"), cats[i], theme_c("hi_fg"), "]", (char *)0)
				: tcat(theme_c("hi_fg"), titoa(i + 1), theme_c("title"), cats[i], " ", (char *)0), mv_r(10), (char *)0);
			if (!editing && !map_has(&menu_mouse_mappings, button_name)) menu_mouse(button_name, y + 6, x + 2 + (15 * i), 3, 15);
		}
		if (pages > 1)
			b_cat(&out, mv_to(y + 6 + height - 1, x + 2), theme_c("hi_fg"), Symbols_title_left_down, Fx_b, Symbols_up, theme_c("title"), " page ",
				titoa(page + 1), "/", titoa(pages), " ", theme_c("hi_fg"), Symbols_down, Fx_ub, Symbols_title_right_down, (char *)0);
		cy = y + 9;
		for (c = 0, i = maxi(0, item_height * page); c++ < item_height && i < n_in_cat; i++) {
			const char *option = menu_categories[selected_cat][i][0];
			char *value = seq(option, "color_theme") ? path_stem_(cfg_getS("color_theme")) : cfg_getAsString(option);
			char *idx_str = ts("");
			if (c - 1 == selected && (selPred & isBrowsable)) {
				const char **optList;
				int n, idx;
				opt_list(option, &optList, &n);
				if (seq(option, "color_theme")) {
					const char *current_theme = cfg_getS(option);
					for (idx = 0; idx < n; idx++) {
						const char *p = optList[idx];
						if (seq(p, current_theme) || seq(path_filename_(p), current_theme) || seq(path_stem_(p), current_theme)
							|| (current_theme[0] == '/' && seq(path_filename_(current_theme), path_filename_(p)))) break;
					}
				}
				else for (idx = 0; idx < n; idx++) if (seq(optList[idx], value)) break;
				idx_str = tcat(" ", titoa(idx + 1), "/", titoa(n), (char *)0);
			}
			b_cat(&out, mv_to(cy++, x + 1), c - 1 == selected ? tcat(theme_c("selected_bg"), theme_c("selected_fg"), (char *)0) : theme_c("title"),
				Fx_b, cjust(tcat(tcap(s_replace(option, "_", " ")), idx_str, (char *)0), 29, 0, 0, 1), (char *)0);
			b_cat(&out, mv_to(cy++, x + 1), c - 1 == selected ? "" : theme_c("main_fg"), Fx_ub, "  ",
				(c - 1 == selected && editing) ? cjust(textedit_str(&editor, 24), 34, 1, 0, 1) : cjust(value, 25, 1, 0, 1), "  ", (char *)0);
			if (c - 1 == selected) {
				const char **desc = menu_categories[selected_cat][i];
				int cyy = y + 7, d;
				if (!editing && ((selPred & is2D) || (selPred & isBrowsable))) {
					b_cat(&out, Fx_b, mv_to(cy - 1, x + 2), Symbols_left, mv_to(cy - 1, x + 28), Symbols_right, (char *)0);
					menu_mouse("left", cy - 2, x, 2, 5);
					menu_mouse("right", cy - 2, x + 25, 2, 5);
				}
				if (selPred & isEditable)
					b_cat(&out, Fx_b, mv_to(cy - 1, x + 28 - (!editing && (selPred & isInt) ? 2 : 0)), tty_mode ? "E" : Symbols_enter, (char *)0);
				b_cat(&out, Fx_reset, theme_c("title"), Fx_b, (char *)0);
				for (d = 0; desc[d]; d++) {
					if (cyy++ == y + 7) continue;
					else if (cyy == y + 10) b_cat(&out, theme_c("main_fg"), Fx_ub, (char *)0);
					else if (cyy > y + height + 4) break;
					b_cat(&out, mv_to(cyy, x + 32), desc[d], (char *)0);
				}
			}
		}
		if (*warnings) {
			const char *cont[1];
			cont[0] = uresize(warnings, 74, 0);
			msgbox_init(&messageBox, mini(78, ulen(warnings, 0) + 10), MB_OK, cont, 1, "warning");
			b_add(&out, msgbox_str(&messageBox));
		}
		b_add(&out, Fx_reset);
		sset(&global_overlay, b_str(&out));
		b_free(&out);
	}

	if (theme_refresh) {
		theme_setTheme();
		draw_banner_gen(0, 0, 0, 1);
		screen_redraw = 1;
		menu_redraw = 1;
		optionsMenu("");
	}
	if (screen_redraw) {
		char *overlay_bkp = xstrdup(global_overlay ? global_overlay : ""), *clock_bkp = xstrdup(global_clock ? global_clock : "");
		draw_calcSizes();
		sset(&global_overlay, overlay_bkp);
		sset(&global_clock, clock_bkp);
		free(overlay_bkp);
		free(clock_bkp);
		recollect = 1;
	}
	if (recollect) {
		runner_run("all", 0, 1);
		retval = NoChange;
	}
	(void)last_sel;
	return menu_redraw ? Changed : retval;
}

static int helpMenu(const char *key) {
	static int y, x, height, page, pages;
	int retval = Changed, nhelp = 0;
	while (help_text_[nhelp][0]) nhelp++;
	if (bg_empty()) page = 0;
	if (menu_redraw) {
		y = maxi(1, term_height / 2 - 4 - nhelp / 2);
		x = term_width / 2 - 39;
		height = mini(term_height - 6, nhelp + 3);
		pages = (int)ceil((double)nhelp / (height - 3));
		page = 0;
		sset(&bg, tcat(draw_banner_gen(y, 0, 1, 0), draw_createBox(x, y + 6, 78, height, theme_c("hi_fg"), 1, "help", "", 0), (char *)0));
	}
	else if (is_in(key, "escape", "q", "h", "backspace", "space", "enter", "mouse_click", (char *)0)) return Closed;
	else if (pages > 1 && is_in(key, "down", "j", "page_down", "tab", "mouse_scroll_down", (char *)0)) { if (++page >= pages) page = 0; }
	else if (pages > 1 && is_in(key, "up", "k", "page_up", "shift_tab", "mouse_scroll_up", (char *)0)) { if (--page < 0) page = pages - 1; }
	else retval = NoChange;

	if (retval == Changed) {
		Buf out;
		int cy = y + 7, c, i;
		memset(&out, 0, sizeof out);
		b_add(&out, bg);
		if (pages > 1)
			b_cat(&out, mv_to(y + height + 6, x + 2), theme_c("hi_fg"), Symbols_title_left_down, Fx_b, Symbols_up, theme_c("title"), " page ",
				titoa(page + 1), "/", titoa(pages), " ", theme_c("hi_fg"), Symbols_down, Fx_ub, Symbols_title_right_down, (char *)0);
		b_cat(&out, mv_to(cy++, x + 1), theme_c("title"), Fx_b, cjust("Key:", 20, 0, 0, 1), "Description:", (char *)0);
		for (c = 0, i = maxi(0, (height - 3) * page); c++ < height - 3 && i < nhelp; i++)
			b_cat(&out, mv_to(cy++, x + 1), theme_c("hi_fg"), Fx_b, cjust(help_text_[i][0], 20, 0, 0, 1), theme_c("main_fg"), Fx_ub, help_text_[i][1], (char *)0);
		b_add(&out, Fx_reset);
		sset(&global_overlay, b_str(&out));
		b_free(&out);
	}
	return menu_redraw ? Changed : retval;
}

static int reniceMenu(const char *key) {
	static int s_pid, have_pid, x, y, selected_nice;
	static char *nice_edit;
	int retval = Changed;
	if (!have_pid) { s_pid = signal_pid(); have_pid = 1; }
	if (!nice_edit) nice_edit = xstrdup("");
	if (bg_empty()) { selected_nice = 0; sset(&nice_edit, ""); }
	if (menu_redraw) {
		x = term_width / 2 - 25;
		y = term_height / 2 - 6;
		sset(&bg, tcat(draw_createBox(x + 2, y, 50, 13, theme_c("hi_fg"), 1, "renice", "", 0), mv_to(y + 2, x + 3), theme_c("title"), Fx_b,
			cjust(tcat("Renice PID ", titoa(s_pid), " (", uresize(pid_name(s_pid), 15, 0), ")", (char *)0), 48, 0, 0, 1), (char *)0));
	}
	else if (is_in(key, "escape", "q", (char *)0)) goto MenuClosing;
	else if (is_in(key, "enter", "space", (char *)0)) {
		if (s_pid > 0) {
			if (*nice_edit) selected_nice = stoi_(nice_edit);
			proc_set_priority(s_pid, selected_nice);
		}
		goto MenuClosing;
	}
	else if (strlen(key) == 1 && ((key[0] >= '0' && key[0] <= '9') || (key[0] == '-' && !*nice_edit))) sset(&nice_edit, tcat(nice_edit, key, (char *)0));
	else if (seq(key, "backspace") && *nice_edit) nice_edit[strlen(nice_edit) - 1] = 0;
	else if (is_in(key, "up", "k", (char *)0)) { if (++selected_nice > 19) selected_nice = -20; sset(&nice_edit, ""); }
	else if (is_in(key, "down", "j", (char *)0)) { if (--selected_nice < -20) selected_nice = 19; sset(&nice_edit, ""); }
	else if (is_in(key, "left", "h", (char *)0)) { if ((selected_nice -= 5) < -20) selected_nice += 40; sset(&nice_edit, ""); }
	else if (is_in(key, "right", "l", (char *)0)) { if ((selected_nice += 5) > 19) selected_nice -= 40; sset(&nice_edit, ""); }
	else retval = NoChange;

	if (retval == Changed) {
		Buf out;
		int cy = y + 4;
		if (*nice_edit) selected_nice = stoi_(nice_edit);
		memset(&out, 0, sizeof out);
		b_cat(&out, bg, mv_to(cy++, x + 3), theme_c("main_fg"), Fx_ub, rjust("Enter nice value: ", 30, 0, 0, 1), theme_c("hi_fg"),
			!*nice_edit ? titoa(selected_nice) : nice_edit, theme_c("main_fg"), Fx_bl, "\xe2\x96\x88", Fx_ubl, (char *)0);
		cy++;
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("\xe2\x86\x91 \xe2\x86\x93", 20, 1, 0, 1), theme_c("main_fg"), Fx_ub, " | To change value.", (char *)0);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("\xe2\x86\x90 \xe2\x86\x92", 20, 1, 0, 1), theme_c("main_fg"), Fx_ub, " | To change value by 5.", (char *)0);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("0-9", 20, 0, 0, 1), theme_c("main_fg"), Fx_ub, " | Enter manually.", (char *)0);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("ENTER", 20, 0, 0, 1), theme_c("main_fg"), Fx_ub, " | To set nice value.", (char *)0);
		b_cat(&out, mv_to(++cy, x + 3), Fx_b, theme_c("hi_fg"), rjust("ESC or 'q'", 20, 0, 0, 1), theme_c("main_fg"), Fx_ub, " | To abort.", (char *)0);
		b_add(&out, Fx_reset);
		sset(&global_overlay, b_str(&out));
		b_free(&out);
	}
	return menu_redraw ? Changed : retval;
MenuClosing:
	have_pid = 0;
	return Closed;
}

typedef int (*MenuFunc)(const char *);
static MenuFunc menuFunc[8] = { sizeError, signalChoose, signalSend, signalReturn, optionsMenu, helpMenu, reniceMenu, mainMenu };

void menu_process(const char *key) {
	int retCode, i;
	if (!key) key = "";
	if (menuMask == 0) {
		menu_active = 0;
		sset(&global_overlay, "");
		runner_pause_output = 0;
		sset(&bg, "");
		currentMenu = -1;
		runner_run("all", 1, 1);
		map_clear(&menu_mouse_mappings, free);
		return;
	}
	if (currentMenu < 0 || !(menuMask & (1 << currentMenu))) {
		menu_active = 1;
		menu_redraw = 1;
		if (((menuMask & ((1 << MENU_MAIN) | (1 << MENU_OPTIONS) | (1 << MENU_HELP) | (1 << MENU_SIGNALCHOOSE)))
			&& (term_width < 80 || term_height < 24)) || (term_width < 50 || term_height < 20)) {
			menuMask = 1 << MENU_SIZEERROR;
		}
		for (i = 0; i < 8; i++) if (menuMask & (1 << i)) currentMenu = i;
	}
	retCode = menuFunc[currentMenu](key);
	if (retCode == Closed) {
		menuMask &= ~(1 << currentMenu);
		map_clear(&menu_mouse_mappings, free);
		sset(&bg, "");
		runner_pause_output = 0;
		menu_process("");
	}
	else if (menu_redraw) {
		menu_redraw = 0;
		runner_run("all", 1, 1);
	}
	else if (retCode == Changed) runner_run("overlay", 0, 0);
	else if (retCode == Switch) {
		runner_pause_output = 0;
		sset(&bg, "");
		menu_redraw = 1;
		map_clear(&menu_mouse_mappings, free);
		menu_process("");
	}
}

void menu_show(int menu, int signal) {
	menuMask |= 1 << menu;
	menu_signalToSend = signal;
	menu_process("");
}
