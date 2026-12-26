/* btop_input.c -- btop's src/btop_input.cpp in C.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   One thread: poll waits on standard input with select, which a signal
   (SIGWINCH, SIGINT) cuts short; interrupt() has nothing to wake. */
#include "btop.h"
#include <signal.h>
#include <unistd.h>
#include <sys/select.h>

static const char *Key_escapes[][2] = {
	{"\033", "escape"}, {"\x12", "ctrl_r"}, {"\n", "enter"}, {" ", "space"}, {"\x7f", "backspace"},
	{"\x08", "backspace"}, {"[A", "up"}, {"OA", "up"}, {"[B", "down"}, {"OB", "down"}, {"[D", "left"},
	{"OD", "left"}, {"[C", "right"}, {"OC", "right"}, {"[2~", "insert"}, {"[4h", "insert"},
	{"[3~", "delete"}, {"[P", "delete"}, {"[H", "home"}, {"[1~", "home"}, {"[F", "end"}, {"[4~", "end"},
	{"[5~", "page_up"}, {"[6~", "page_down"}, {"\t", "tab"}, {"[Z", "shift_tab"}, {"OP", "f1"},
	{"OQ", "f2"}, {"OR", "f3"}, {"OS", "f4"}, {"[15~", "f5"}, {"[17~", "f6"}, {"[18~", "f7"},
	{"[19~", "f8"}, {"[20~", "f9"}, {"[21~", "f10"}, {"[23~", "f11"}, {"[24~", "f12"},
	{0, 0}
};

int input_polling;
int input_mouse_pos[2];
static int dragging_scroll;
static char *history[50];
static char *old_filter;
static Buf input;

/* BTOP_KEYS=FILE: keys from a file instead of the terminal, a key a line
   (as Input::get names them, or a character), for the tests */
static FILE *keyfile;
static int keyfile_checked;

static FILE *key_source(void) {
	if (!keyfile_checked) {
		const char *k = getenv("BTOP_KEYS");
		keyfile_checked = 1;
		if (k && *k) keyfile = fopen(k, "r");
	}
	return keyfile;
}

int input_poll(u64 timeout) {
	fd_set fds;
	struct timeval wait, *waitptr = 0;
	FILE *kf = key_source();
	if (kf) {
		char line[256];
		int k;
		if (!fgets(line, sizeof line, kf)) { fclose(kf); keyfile = 0; return 0; }
		k = (int)strlen(line);
		if (k && line[k - 1] == '\n') line[--k] = 0;
		b_clear(&input);
		b_add(&input, line);
		return 1;
	}
	input_polling = 1;
	FD_ZERO(&fds);
	FD_SET(0, &fds);
	if (timeout != (u64)-1) {
		wait.tv_sec = (long)(timeout / 1000);
		wait.tv_usec = (long)(timeout % 1000) * 1000;
		waitptr = &wait;
	}
	/* BTOP_NOTTY (a test's run): standard input is not a keyboard but what
	   ran btop -- a shell reading a script -- whose next lines are not keys.
	   Only BTOP_KEYS's are; otherwise the wait, and no key. */
	if (getenv("BTOP_NOTTY") && *getenv("BTOP_NOTTY")) {
		if (waitptr) usleep((int)(timeout * 1000));
		input_polling = 0;
		return 0;
	}
	if (select(1, &fds, 0, 0, waitptr) > 0) {
		char buf[1024];
		int count;
		b_clear(&input);
		while ((count = (int)read(0, buf, sizeof buf)) > 0) {
			b_addn(&input, buf, count);
			if (count < (int)sizeof buf) break;
		}
		input_polling = 0;
		return input.n > 0;
	}
	input_polling = 0;
	return 0;
}

char *input_get(void) {
	char *key = b_tmp(&input);
	int named = 0;
	if (keyfile_checked && keyfile) {
		/* a test's key line: a key's name passes as it is; mouse:COL:LINE:EVENT
		   becomes the terminal's report of that click */
		if (sstarts(key, "mouse:")) {
			int col = 0, line = 0;
			char ev[32];
			ev[0] = 0;
			sscanf(key, "mouse:%d:%d:%31s", &col, &line, ev);
			key = tf("\033[<%s;%d;%d%s", seq(ev, "drag") ? "32" : seq(ev, "up") ? "64" : seq(ev, "down") ? "65" : "0",
				col, line, seq(ev, "release") ? "m" : "M");
		}
		else if (strlen(key) > 1 && key[0] != 27) named = 1;
	}
	if (*key && !named) {
		if (strlen(key) > 1 && key[0] == Fx_e[0]) key++;
		if (sstarts(key, "[<")) {
			const char *kv = key, *mouse_event = "";
			if (sstarts(kv, "[<0;") && strchr(kv, 'M')) { mouse_event = "mouse_click"; kv += 4; }
			else if (sstarts(kv, "[<32;")) { mouse_event = "mouse_drag"; kv += 5; }
			else if (sstarts(kv, "[<0;") && sends(kv, "m")) { mouse_event = "mouse_release"; kv += 4; }
			else if (sstarts(kv, "[<64;")) { mouse_event = "mouse_scroll_up"; kv += 5; }
			else if (sstarts(kv, "[<65;")) { mouse_event = "mouse_scroll_down"; kv += 5; }
			else key = ts("");
			if (cfg_getB("proc_filtering")) {
				if (seq(mouse_event, "mouse_click")) return ts(mouse_event);
				return ts("");
			}
			if (*key) {
				const char *semi = strchr(kv, ';');
				int ok;
				input_mouse_pos[0] = (int)stoll_(kv, &ok);
				if (!ok || !semi) mouse_event = "";
				else {
					input_mouse_pos[1] = (int)stoll_(semi + 1, &ok);
					if (!ok) mouse_event = "";
				}
				key = ts(mouse_event);
				if (seq(key, "mouse_click") || seq(key, "mouse_drag")) {
					int col = input_mouse_pos[0], line = input_mouse_pos[1];
					MapE *e;
					Map *m = menu_active ? &menu_mouse_mappings : &input_mouse_mappings;
					MAP_EACH(m, e) {
						Mouse_loc *pos = e->val;
						if (col >= pos->col && col < pos->col + pos->width && line >= pos->line && line < pos->line + pos->height) {
							key = ts(e->key);
							break;
						}
					}
				}
			}
		}
		else {
			int i;
			for (i = 0; Key_escapes[i][0]; i++) if (seq(Key_escapes[i][0], key)) break;
			if (Key_escapes[i][0]) key = ts(Key_escapes[i][1]);
			else if (ulen(key, 0) > 1) key = ts("");
		}
	}
	if (*key) {
		free(history[0]);
		memmove(history, history + 1, 49 * sizeof(char *));
		history[49] = xstrdup(key);
	}
	return key;
}

char *input_wait(void) {
	while (!input_poll((u64)-1)) {}
	return input_get();
}

void input_interrupt(void) {}
void input_clear(void) {}

static int history_all(const char *k) {
	int i;
	for (i = 0; i < 50; i++) if (!history[i] || !seq(history[i], k)) return 0;
	return 1;
}

void input_process(const char *key) {
	int filtering, vim_keys;
	const char *help_key, *kill_key;
	if (!*key) return;
	filtering = cfg_getB("proc_filtering");
	vim_keys = cfg_getB("vim_keys");
	help_key = vim_keys ? "H" : "h";
	kill_key = vim_keys ? "K" : "k";
	if (!filtering) {
		int keep_going = 0;
		if (seq(key, "q")) clean_quit(0);
		else if (is_in(key, "escape", "m", (char *)0)) { menu_show(MENU_MAIN, -1); return; }
		else if (is_in(key, "f1", "?", help_key, (char *)0)) { menu_show(MENU_HELP, -1); return; }
		else if (is_in(key, "f2", "o", (char *)0)) { menu_show(MENU_OPTIONS, -1); return; }
		else if (strlen(key) == 1 && isint_(key)) {
			static const char *boxes[5] = { "", "cpu", "mem", "net", "proc" };
			int intKey = atoi(key);
			if (vm_mode && intKey == 5) {   /* vmtop: the machines box */
				vm_shown = !vm_shown;
				draw_calcSizes();
				draw_update_clock(1);
				runner_run("all", 0, 1);
				return;
			}
			if (intKey == 0 || intKey > 4) return;
			if (!cfg_toggle_box(boxes[intKey])) { menu_show(MENU_SIZEERROR, -1); return; }
			cfg_current_preset = -1;
			draw_calcSizes();
			draw_update_clock(1);
			runner_run("all", 0, 1);
			return;
		}
		else if (is_in(key, "p", "P", (char *)0) && !seq(cfg_getS("disable_presets"), "All")) {
			int old_preset = cfg_current_preset, first_preset;
			if (seq(cfg_getS("disable_presets"), "Default") && cfg_preset_list.n <= 1) return;
			first_preset = seq(cfg_getS("disable_presets"), "Default") ? 1 : 0;
			if (seq(cfg_getS("disable_presets"), "Custom")) cfg_current_preset = 0;
			else if (cfg_current_preset >= 0) {
				if (seq(key, "p")) { if (++cfg_current_preset >= cfg_preset_list.n) cfg_current_preset = first_preset; }
				else if (--cfg_current_preset < first_preset) cfg_current_preset = cfg_preset_list.n - 1;
			}
			else cfg_current_preset = seq(key, "p") ? first_preset : cfg_preset_list.n - 1;
			if (cfg_current_preset == old_preset) return;
			if (!cfg_apply_preset(cfg_preset_list.a[cfg_current_preset])) {
				menu_show(MENU_SIZEERROR, -1);
				cfg_current_preset = old_preset;
				return;
			}
			draw_calcSizes();
			draw_update_clock(1);
			runner_run("all", 0, 1);
			return;
		}
		else if (seq(key, "ctrl_r")) { global_reload_conf = 1; return; }
		else if (vm_mode && is_in(key, "<", ">", (char *)0)) {   /* vmtop: whose tasks */
			vm_choose(seq(key, ">") ? 1 : -1);
			cfg_setI("selected_pid", 0);
			cfg_setB("show_detailed", 0);
			proc_selected = 0; proc_start = 0;
			runner_run("all", 0, 1);
			return;
		}
		else if (seq(key, "mouse_release")) dragging_scroll = 0;
		else keep_going = 1;
		if (!keep_going) return;
	}

	if (proc_shown) {
		int keep_going = 0, no_update = 1, redraw = 1;
		if (filtering) {
			if (seq(key, "enter") || seq(key, "down")) {
				cfg_setS("proc_filter", proc_filter.text);
				cfg_setB("proc_filtering", 0);
				sset(&old_filter, "");
				if (seq(key, "down")) {
					cfg_unlock();
					cfg_lock();
					input_process("down");
					return;
				}
			}
			else if (seq(key, "escape") || seq(key, "mouse_click")) {
				cfg_setS("proc_filter", old_filter ? old_filter : "");
				cfg_setB("proc_filtering", 0);
				sset(&old_filter, "");
			}
			else if (textedit_command(&proc_filter, key)) {
				if (!seq(cfg_getS("proc_filter"), proc_filter.text)) cfg_setS("proc_filter", proc_filter.text);
			}
			else return;
		}
		else if (seq(key, "left") || (vim_keys && seq(key, "h"))) {
			int cur_i = 0, n = 0;
			while (proc_sort_vector[n]) n++;
			while (cur_i < n && !seq(proc_sort_vector[cur_i], cfg_getS("proc_sorting"))) cur_i++;
			if (--cur_i < 0) cur_i = n - 1;
			cfg_setS("proc_sorting", proc_sort_vector[cur_i]);
			cfg_setB("update_following", 1);
			if (cfg_getB("proc_tree")) no_update = 0;
		}
		else if (seq(key, "right") || (vim_keys && seq(key, "l"))) {
			int cur_i = 0, n = 0;
			while (proc_sort_vector[n]) n++;
			while (cur_i < n && !seq(proc_sort_vector[cur_i], cfg_getS("proc_sorting"))) cur_i++;
			if (++cur_i > n - 1) cur_i = 0;
			cfg_setS("proc_sorting", proc_sort_vector[cur_i]);
			cfg_setB("update_following", 1);
			if (cfg_getB("proc_tree")) no_update = 0;
		}
		else if (is_in(key, "f", "/", (char *)0)) {
			cfg_flip("proc_filtering");
			textedit_init(&proc_filter, cfg_getS("proc_filter"), 0);
			sset(&old_filter, proc_filter.text);
		}
		else if (seq(key, "e")) {
			cfg_flip("proc_tree");
			no_update = 0;
			cfg_setB("update_following", 1);
		}
		else if (seq(key, "E") && cfg_getB("proc_tree")) {
			proc_collapse_all = 1;
			no_update = 0;
		}
		else if (seq(key, "u")) cfg_flip("pause_proc_list");
		else if (seq(key, "F")) {
			if (cfg_getI("proc_selected") != 0 && cfg_getI("followed_pid") != cfg_getI("selected_pid")) {
				cfg_setB("follow_process", 1);
				cfg_setI("followed_pid", cfg_getI("selected_pid"));
				cfg_setB("update_following", 1);
			}
			else if (cfg_getB("show_detailed") && cfg_getI("proc_selected") == 0 && cfg_getI("followed_pid") != cfg_getI("detailed_pid")) {
				cfg_setB("follow_process", 1);
				cfg_setI("followed_pid", cfg_getI("detailed_pid"));
				cfg_setB("update_following", 1);
			}
			else if (cfg_getB("follow_process")) {
				cfg_flip("follow_process");
				if (cfg_getB("should_selection_return_to_followed")) cfg_setI("proc_selected", cfg_getI("proc_followed"));
				else if (cfg_getB("show_detailed") && cfg_getI("followed_pid") == cfg_getI("detailed_pid"))
					cfg_setI("restore_detailed_pid", cfg_getI("detailed_pid"));
				cfg_setI("followed_pid", 0);
				cfg_setI("proc_followed", 0);
			}
		}
		else if (seq(key, "r")) {
			cfg_flip("proc_reversed");
			cfg_setB("update_following", 1);
		}
		else if (seq(key, "c")) cfg_flip("proc_per_core");
		else if (seq(key, "%")) cfg_flip("proc_mem_bytes");
		else if (seq(key, "delete") && *cfg_getS("proc_filter")) cfg_setS("proc_filter", "");
		else if (sstarts(key, "mouse_")) {
			int col = input_mouse_pos[0], line = input_mouse_pos[1];
			const int y = cfg_getB("show_detailed") ? proc_y + 8 : proc_y;
			const int height = cfg_getB("show_detailed") ? proc_height - 8 : proc_height;
			const int in_proc_box = col >= proc_x + 1 && col < proc_x + proc_width && line >= y + 1 && line < y + height - 1;
			redraw = 0;
			if (seq(key, "mouse_click")) {
				if (in_proc_box) {
					if (col < proc_x + proc_width - 2) {
						const int current_selection = cfg_getI("proc_selected");
						if (current_selection == line - y - 1) {
							redraw = 1;
							if (cfg_getB("proc_tree")) {
								const int x_pos = col - proc_x, offset = cfg_getI("selected_depth") * 3;
								if (x_pos > offset && x_pos < 4 + offset) { input_process("space"); return; }
							}
							input_process("enter");
							return;
						}
						else if (cfg_getB("proc_banner_shown") && line == y + height - 2) return;
						else if (current_selection == 0 || line - y - 1 == 0) redraw = 1;
						if (cfg_getB("follow_process") && !cfg_getB("pause_proc_list")) {
							cfg_flip("follow_process");
							cfg_setI("followed_pid", 0);
							cfg_setI("proc_followed", 0);
							redraw = 1;
						}
						cfg_setI("proc_selected", line - y - 1);
					}
					else if (line == y + 1) { if (proc_selection("page_up") == -1) return; }
					else if (line == y + height - 2) { if (proc_selection("page_down") == -1) return; }
					else if (line == y + 2 + proc_scroll_pos) dragging_scroll = 1;
					else if (proc_selection(tcat("mousey", titoa(line - y - 2), (char *)0)) == -1) return;
				}
				else if (cfg_getI("proc_selected") > 0) {
					cfg_setI("proc_selected", 0);
					if (cfg_getB("follow_process") && !cfg_getB("pause_proc_list")) {
						cfg_flip("follow_process");
						cfg_setI("followed_pid", 0);
						cfg_setI("proc_followed", 0);
					}
					redraw = 1;
				}
			}
			else if (sstarts(key, "mouse_scroll_") && in_proc_box) goto proc_mouse_scroll;
			else if (seq(key, "mouse_drag") && dragging_scroll) proc_selection(tcat("mousey", titoa(line - y - 2), (char *)0));
			else keep_going = 1;
		}
		else if (is_in(key, "enter", "info_enter", (char *)0)) {
			if (cfg_getI("proc_selected") == 0 && !cfg_getB("show_detailed")) return;
			else if (cfg_getI("proc_selected") > 0 && cfg_getI("detailed_pid") != cfg_getI("selected_pid")) {
				cfg_setI("detailed_pid", cfg_getI("selected_pid"));
				cfg_setI("proc_last_selected", cfg_getI("proc_selected"));
				cfg_setI("proc_selected", 0);
				if (cfg_getB("proc_follow_detailed")) {
					cfg_setB("follow_process", 1);
					cfg_setI("followed_pid", cfg_getI("selected_pid"));
				}
				cfg_setB("show_detailed", 1);
			}
			else if (cfg_getB("show_detailed")) {
				if (cfg_getB("proc_follow_detailed")) {
					cfg_setI("restore_detailed_pid", cfg_getI("detailed_pid"));
					if (cfg_getB("follow_process") && cfg_getI("followed_pid") == cfg_getI("detailed_pid")) {
						cfg_flip("follow_process");
						cfg_setI("followed_pid", 0);
						cfg_setI("proc_followed", 0);
					}
				}
				else if (cfg_getI("proc_last_selected") > 0) cfg_setI("proc_selected", cfg_getI("proc_last_selected"));
				cfg_setI("proc_last_selected", 0);
				cfg_setI("detailed_pid", 0);
				cfg_setB("show_detailed", 0);
			}
			cfg_setB("update_following", 1);
		}
		else if (is_in(key, "+", "-", "space", "C", "=", (char *)0) && cfg_getB("proc_tree")) {
			const int is_following_detailed = cfg_getB("follow_process") && cfg_getI("followed_pid") == cfg_getI("detailed_pid");
			if (cfg_getI("proc_selected") > 0 || is_following_detailed) {
				int pid = is_following_detailed && cfg_getI("proc_selected") == 0 ? cfg_getI("followed_pid") : cfg_getI("selected_pid");
				if (seq(key, "+") || seq(key, "space") || seq(key, "=")) proc_expand = pid;
				if (seq(key, "-") || seq(key, "space")) proc_collapse = pid;
				if (seq(key, "C")) proc_toggle_children = pid;
				no_update = 0;
			}
			else keep_going = 1;
		}
		else if (is_in(key, "t", kill_key, (char *)0) && (cfg_getB("show_detailed") || cfg_getI("selected_pid") > 0)) {
			if (cfg_getB("show_detailed") && cfg_getI("proc_selected") == 0 && proc_detailed.status && seq(proc_detailed.status, "Dead")) return;
			menu_show(MENU_SIGNALSEND, seq(key, "t") ? SIGTERM : SIGKILL);
			return;
		}
		else if (seq(key, "s") && (cfg_getB("show_detailed") || cfg_getI("selected_pid") > 0)) {
			if (cfg_getB("show_detailed") && cfg_getI("proc_selected") == 0 && proc_detailed.status && seq(proc_detailed.status, "Dead")) return;
			menu_show(MENU_SIGNALCHOOSE, -1);
			return;
		}
		else if (seq(key, "N") && (cfg_getB("show_detailed") || cfg_getI("selected_pid") > 0)) {
			if (cfg_getB("show_detailed") && cfg_getI("proc_selected") == 0 && proc_detailed.status && seq(proc_detailed.status, "Dead")) return;
			menu_show(MENU_RENICE, -1);
			return;
		}
		else if (is_in(key, "up", "down", "page_up", "page_down", "home", "end", (char *)0) || (vim_keys && is_in(key, "j", "k", "g", "G", (char *)0))) {
			int old_selected, new_selected;
proc_mouse_scroll:
			redraw = 0;
			old_selected = cfg_getI("proc_selected");
			new_selected = proc_selection(key);
			if (new_selected == -1) return;
			else if (old_selected != new_selected && (old_selected == 0 || new_selected == 0)) redraw = 1;
		}
		else keep_going = 1;
		if (!keep_going) {
			runner_run("proc", no_update, redraw);
			runner_run("cpu", no_update, redraw);
			return;
		}
	}

	if (cpu_shown) {
		static u64 last_press;
		int keep_going = 0, no_update = 1, redraw = 1;
		if ((seq(key, "+") || seq(key, "=")) && cfg_getI("update_ms") <= 86399900) {
			int add = (cfg_getI("update_ms") <= 86399000 && last_press >= time_ms() - 200 && history_all("+")) ? 1000 : 100;
			cfg_setI("update_ms", cfg_getI("update_ms") + add);
			last_press = time_ms();
			redraw = 1;
		}
		else if (seq(key, "-") && cfg_getI("update_ms") >= 200) {
			int sub = (cfg_getI("update_ms") >= 2000 && last_press >= time_ms() - 200 && history_all("-")) ? 1000 : 100;
			cfg_setI("update_ms", cfg_getI("update_ms") - sub);
			last_press = time_ms();
			redraw = 1;
		}
		else keep_going = 1;
		if (!keep_going) { runner_run("cpu", no_update, redraw); return; }
	}

	if (mem_shown) {
		int keep_going = 0, no_update = 1, redraw = 1;
		if (seq(key, "i")) cfg_flip("io_mode");
		else if (seq(key, "d")) {
			cfg_flip("show_disks");
			no_update = 0;
			draw_calcSizes();
		}
		else keep_going = 1;
		if (!keep_going) { runner_run("mem", no_update, redraw); return; }
	}

	if (net_shown) {
		int keep_going = 0, no_update = 1, redraw = 1;
		if (is_in(key, "b", "n", (char *)0)) {
			int c_index = vs_index(&net_interfaces, net_selected_iface ? net_selected_iface : "");
			if (c_index != net_interfaces.n) {
				if (seq(key, "b")) { if (--c_index < 0) c_index = net_interfaces.n - 1; }
				else if (seq(key, "n")) { if (++c_index == net_interfaces.n) c_index = 0; }
				sset(&net_selected_iface, net_interfaces.a[c_index]);
				net_rescale = 1;
			}
		}
		else if (seq(key, "y")) { cfg_flip("net_sync"); net_rescale = 1; }
		else if (seq(key, "a")) { cfg_flip("net_auto"); net_rescale = 1; }
		else if (seq(key, "z")) {
			net_info *ndev = net_current(net_selected_iface ? net_selected_iface : "");
			if (ndev) {
				if (ndev->stat[0].offset + ndev->stat[1].offset > 0) { ndev->stat[0].offset = 0; ndev->stat[1].offset = 0; }
				else {
					ndev->stat[0].offset = ndev->stat[0].last + ndev->stat[0].rollover;
					ndev->stat[1].offset = ndev->stat[1].last + ndev->stat[1].rollover;
				}
			}
			no_update = 0;
		}
		else keep_going = 1;
		if (!keep_going) { runner_run("net", no_update, redraw); return; }
	}
}
