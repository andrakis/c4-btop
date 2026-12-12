/* btop_config.c -- btop's src/btop_config.cpp in C.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   As btop is built for Linux without GPU support: freq_mode is here, the
   gpu options are not (but graph_symbol_gpu, which btop always has). The
   config directory's "writable" test is access(W_OK) where btop also asks
   statvfs whether its file system is read-only. */
#include "btop.h"
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>

const char *cfg_valid_graph_symbols[] = { "braille", "block", "tty", 0 };
const char *cfg_valid_graph_symbols_def[] = { "default", "braille", "block", "tty", 0 };
const char *cfg_valid_boxes[] = { "cpu", "mem", "net", "proc", 0 };
const char *cfg_temp_scales[] = { "celsius", "fahrenheit", "kelvin", "rankine", 0 };
const char *cfg_freq_modes[] = { "first", "range", "lowest", "highest", "average", 0 };
const char *cfg_base_10_bitrate_values[] = { "Auto", "True", "False", 0 };
const char *cfg_disable_preset_options[] = { "Off", "Default", "Custom", "All", 0 };

static int locked;
int cfg_write_new;
char *cfg_conf_dir, *cfg_conf_file, *cfg_validError;
VecS cfg_current_boxes, cfg_preset_list, cfg_available_batteries;
int cfg_current_preset = -1;

static const char *descriptions[][2] = {
	{"color_theme", 		"#* Name of a btop++/bpytop/bashtop formatted \".theme\" file, \"Default\" and \"TTY\" for builtin themes.\n"
							"#* Themes should be placed in \"../share/btop/themes\" relative to binary or \"$HOME/.config/btop/themes\""},
	{"theme_background", 	"#* If the theme set background should be shown, set to False if you want terminal background transparency."},
	{"truecolor", 			"#* Sets if 24-bit truecolor should be used, will convert 24-bit colors to 256 color (6x6x6 color cube) if false."},
	{"force_tty", 			"#* Set to true to force tty mode regardless if a real tty has been detected or not.\n"
							"#* Will force 16-color mode and TTY theme, set all graph symbols to \"tty\" and swap out other non tty friendly symbols."},
	{"disable_presets",		"#* Option to disable presets. Either the default preset, custom presets, or all presets.\n"
							"#* \"Off\" All presets are enabled.\n"
							"#* \"Default\" preset is disabled."
							"#* \"Custom\" presets are disabled."
							"#* \"All\" presets are disabled."},
	{"presets",				"#* Define presets for the layout of the boxes. Preset 0 is always all boxes shown with default settings. Max 9 presets.\n"
							"#* Format: \"box_name:P:G,box_name:P:G\" P=(0 or 1) for alternate positions, G=graph symbol to use for box.\n"
							"#* Use whitespace \" \" as separator between different presets.\n"
							"#* Example: \"cpu:0:default,mem:0:tty,proc:1:default cpu:0:braille,proc:0:tty\""},
	{"vim_keys",			"#* Set to True to enable \"h,j,k,l,g,G\" keys for directional control in lists.\n"
							"#* Conflicting keys for h:\"help\" and k:\"kill\" is accessible while holding shift."},
	{"disable_mouse", "#* Disable all mouse events."},
	{"rounded_corners",		"#* Rounded corners on boxes, is ignored if TTY mode is ON."},
	{"terminal_sync", 		"#* Use terminal synchronized output sequences to reduce flickering on supported terminals."},
	{"graph_symbol", 		"#* Default symbols to use for graph creation, \"braille\", \"block\" or \"tty\".\n"
							"#* \"braille\" offers the highest resolution but might not be included in all fonts.\n"
							"#* \"block\" has half the resolution of braille but uses more common characters.\n"
							"#* \"tty\" uses only 3 different symbols but will work with most fonts and should work in a real TTY.\n"
							"#* Note that \"tty\" only has half the horizontal resolution of the other two, so will show a shorter historical view."},
	{"graph_symbol_cpu", 	"# Graph symbol to use for graphs in cpu box, \"default\", \"braille\", \"block\" or \"tty\"."},
	{"graph_symbol_mem", 	"# Graph symbol to use for graphs in cpu box, \"default\", \"braille\", \"block\" or \"tty\"."},
	{"graph_symbol_net", 	"# Graph symbol to use for graphs in cpu box, \"default\", \"braille\", \"block\" or \"tty\"."},
	{"graph_symbol_proc", 	"# Graph symbol to use for graphs in cpu box, \"default\", \"braille\", \"block\" or \"tty\"."},
	{"shown_boxes", 		"#* Manually set which boxes to show. Available values are \"cpu mem net proc\" and \"gpu0\" through \"gpu5\", separate values with whitespace."},
	{"update_ms", 			"#* Update time in milliseconds, recommended 2000 ms or above for better sample times for graphs."},
	{"proc_sorting",		"#* Processes sorting, \"pid\" \"program\" \"arguments\" \"threads\" \"user\" \"memory\" \"cpu lazy\" \"cpu direct\",\n"
							"#* \"cpu lazy\" sorts top process over time (easier to follow), \"cpu direct\" updates top process directly."},
	{"proc_reversed",		"#* Reverse sorting order, True or False."},
	{"proc_tree",			"#* Show processes as a tree."},
	{"proc_colors", 		"#* Use the cpu graph colors in the process list."},
	{"proc_gradient", 		"#* Use a darkening gradient in the process list."},
	{"proc_per_core", 		"#* If process cpu usage should be of the core it's running on or usage of the total available cpu power."},
	{"proc_mem_bytes", 		"#* Show process memory as bytes instead of percent."},
	{"proc_cpu_graphs",     "#* Show cpu graph for each process."},
	{"proc_info_smaps",		"#* Use /proc/[pid]/smaps for memory information in the process info box (very slow but more accurate)"},
	{"proc_left",			"#* Show proc box on left side of screen instead of right."},
	{"proc_filter_kernel",  "#* (Linux) Filter processes tied to the Linux kernel(similar behavior to htop)."},
	{"proc_follow_detailed",	"#* Should the process list follow the selected process when detailed view is open."},
	{"proc_aggregate",		"#* In tree-view, always accumulate child process resources in the parent process."},
	{"proc_tree_auto_collapse", "#* In tree-view, auto-collapse processes with this many or more direct children when\n"
								"#* entering tree mode. 0 to disable. Useful for collapsing multi-process apps like browsers."},
	{"keep_dead_proc_usage", "#* Should cpu and memory usage display be preserved for dead processes when paused."},
	{"cpu_graph_upper", 	"#* Sets the CPU stat shown in upper half of the CPU graph, \"total\" is always available.\n"
							"#* Select from a list of detected attributes from the options menu."},
	{"cpu_graph_lower", 	"#* Sets the CPU stat shown in lower half of the CPU graph, \"total\" is always available.\n"
							"#* Select from a list of detected attributes from the options menu."},
	{"cpu_invert_lower", 	"#* Toggles if the lower CPU graph should be inverted."},
	{"cpu_single_graph", 	"#* Set to True to completely disable the lower CPU graph."},
	{"cpu_bottom",			"#* Show cpu box at bottom of screen instead of top."},
	{"show_uptime", 		"#* Shows the system uptime in the CPU box."},
	{"show_cpu_watts",		"#* Shows the CPU package current power consumption in watts. Requires running `make setcap` or `make setuid` or running with sudo."},
	{"check_temp", 			"#* Show cpu temperature."},
	{"cpu_sensor", 			"#* Which sensor to use for cpu temperature, use options menu to select from list of available sensors."},
	{"show_coretemp", 		"#* Show temperatures for cpu cores also if check_temp is True and sensors has been found."},
	{"cpu_core_map",		"#* Set a custom mapping between core and coretemp, can be needed on certain cpus to get correct temperature for correct core.\n"
							"#* Use lm-sensors or similar to see which cores are reporting temperatures on your machine.\n"
							"#* Format \"x:y\" x=core with wrong temp, y=core with correct temp, use space as separator between multiple entries.\n"
							"#* Example: \"4:0 5:1 6:3\""},
	{"temp_scale", 			"#* Which temperature scale to use, available values: \"celsius\", \"fahrenheit\", \"kelvin\" and \"rankine\"."},
	{"base_10_sizes",		"#* Use base 10 for bits/bytes sizes, KB = 1000 instead of KiB = 1024."},
	{"show_cpu_freq", 		"#* Show CPU frequency."},
	{"freq_mode",				"#* How to calculate CPU frequency, available values: \"first\", \"range\", \"lowest\", \"highest\" and \"average\"."},
	{"clock_format", 		"#* Draw a clock at top of screen, formatting according to strftime, empty string to disable.\n"
							"#* Special formatting: /host = hostname | /user = username | /uptime = system uptime"},
	{"background_update", 	"#* Update main ui in background when menus are showing, set this to false if the menus is flickering too much for comfort."},
	{"custom_cpu_name", 	"#* Custom cpu model name, empty string to disable."},
	{"disks_filter", 		"#* Optional filter for shown disks, should be full path of a mountpoint, separate multiple values with whitespace \" \".\n"
								"#* Only disks matching the filter will be shown. Prepend exclude= to only show disks not matching the filter. Examples: disks_filter=\"/boot /home/user\", disks_filter=\"exclude=/boot /home/user\""},
	{"mem_graphs", 			"#* Show graphs instead of meters for memory values."},
	{"mem_below_net",		"#* Show mem box below net box instead of above."},
	{"zfs_arc_cached",		"#* Count ZFS ARC in cached and available memory."},
	{"show_swap", 			"#* If swap memory should be shown in memory box."},
	{"swap_disk", 			"#* Show swap as a disk, ignores show_swap value above, inserts itself after first disk."},
	{"show_disks", 			"#* If mem box should be split to also show disks info."},
	{"only_physical", 		"#* Filter out non physical disks. Set this to False to include network disks, RAM disks and similar."},
	{"use_fstab", 			"#* Read disks list from /etc/fstab. This also disables only_physical."},
	{"zfs_hide_datasets",		"#* Setting this to True will hide all datasets, and only show ZFS pools. (IO stats will be calculated per-pool)"},
	{"disk_free_priv",		"#* Set to true to show available disk space for privileged users."},
	{"show_io_stat", 		"#* Toggles if io activity % (disk busy time) should be shown in regular disk usage view."},
	{"io_mode", 			"#* Toggles io mode for disks, showing big graphs for disk read/write speeds."},
	{"io_graph_combined", 	"#* Set to True to show combined read/write io graphs in io mode."},
	{"io_graph_speeds", 	"#* Set the top speed for the io graphs in MiB/s (100 by default), use format \"mountpoint:speed\" separate disks with whitespace \" \".\n"
							"#* Example: \"/mnt/media:100 /:20 /boot:1\"."},
	{"swap_upload_download", "#* Swap the positions of the upload and download speed graphs. When true, upload will be on top."},
	{"net_download", 		"#* Set fixed values for network graphs in Mebibits. Is only used if net_auto is also set to False."},
	{"net_upload", ""},
	{"net_auto", 			"#* Use network graphs auto rescaling mode, ignores any values set above and rescales down to 10 Kibibytes at the lowest."},
	{"net_sync", 			"#* Sync the auto scaling for download and upload to whichever currently has the highest scale."},
	{"net_iface", 			"#* Starts with the Network Interface specified here."},
	{"base_10_bitrate",     "#* \"True\" shows bitrates in base 10 (Kbps, Mbps). \"False\" shows bitrates in binary sizes (Kibps, Mibps, etc.). \"Auto\" uses base_10_sizes."},
	{"show_battery", 		"#* Show battery stats in top right if battery is present."},
	{"selected_battery",	"#* Which battery to use if multiple are present. \"Auto\" for auto detection."},
	{"show_battery_watts",	"#* Show power stats of battery next to charge indicator."},
	{"log_level", 			"#* Set loglevel for \"~/.local/state/btop.log\" levels are: \"ERROR\" \"WARNING\" \"INFO\" \"DEBUG\".\n"
							"#* The level set includes all lower levels, i.e. \"DEBUG\" will show all logging info."},
	{"save_config_on_exit",  "#* Automatically save current settings to config file on exit."},
	{0, 0}
};

static const char *strings_def[][2] = {
	{"color_theme", "Default"}, {"shown_boxes", "cpu mem net proc"}, {"graph_symbol", "braille"},
	{"disable_presets", "Off"},
	{"presets", "cpu:1:default,proc:0:default cpu:0:default,mem:0:default,net:0:default cpu:0:block,net:0:tty"},
	{"graph_symbol_cpu", "default"}, {"graph_symbol_gpu", "default"}, {"graph_symbol_mem", "default"},
	{"graph_symbol_net", "default"}, {"graph_symbol_proc", "default"}, {"proc_sorting", "cpu lazy"},
	{"cpu_graph_upper", "Auto"}, {"cpu_graph_lower", "Auto"}, {"cpu_sensor", "Auto"},
	{"selected_battery", "Auto"}, {"cpu_core_map", ""}, {"temp_scale", "celsius"},
	{"freq_mode", "first"}, {"clock_format", "%X"}, {"custom_cpu_name", ""}, {"disks_filter", ""},
	{"io_graph_speeds", ""}, {"net_iface", ""}, {"base_10_bitrate", "Auto"}, {"log_level", "WARNING"},
	{"proc_filter", ""}, {"proc_command", ""}, {"selected_name", ""},
	{0, 0}
};

static const struct { const char *name; int v; } bools_def[] = {
	{"theme_background", 1}, {"truecolor", 1}, {"rounded_corners", 1}, {"proc_reversed", 0},
	{"proc_tree", 0}, {"proc_colors", 1}, {"proc_gradient", 1}, {"proc_per_core", 0},
	{"proc_mem_bytes", 1}, {"proc_cpu_graphs", 1}, {"proc_info_smaps", 0}, {"proc_left", 0},
	{"proc_filter_kernel", 0}, {"cpu_invert_lower", 1}, {"cpu_single_graph", 0}, {"cpu_bottom", 0},
	{"show_uptime", 1}, {"show_cpu_watts", 1}, {"check_temp", 1}, {"show_coretemp", 1},
	{"show_cpu_freq", 1}, {"background_update", 1}, {"mem_graphs", 1}, {"mem_below_net", 0},
	{"zfs_arc_cached", 1}, {"show_swap", 1}, {"swap_disk", 1}, {"show_disks", 1},
	{"only_physical", 1}, {"use_fstab", 1}, {"zfs_hide_datasets", 0}, {"show_io_stat", 1},
	{"io_mode", 0}, {"swap_upload_download", 0}, {"base_10_sizes", 0}, {"io_graph_combined", 0},
	{"net_auto", 1}, {"net_sync", 1}, {"show_battery", 1}, {"show_battery_watts", 1},
	{"vim_keys", 0}, {"tty_mode", 0}, {"disk_free_priv", 0}, {"force_tty", 0}, {"lowcolor", 0},
	{"show_detailed", 0}, {"proc_filtering", 0}, {"proc_aggregate", 0}, {"pause_proc_list", 0},
	{"keep_dead_proc_usage", 0}, {"proc_banner_shown", 0}, {"proc_follow_detailed", 1},
	{"follow_process", 0}, {"update_following", 0}, {"should_selection_return_to_followed", 0},
	{"terminal_sync", 1}, {"save_config_on_exit", 1}, {"disable_mouse", 0},
	{0, 0}
};

static const struct { const char *name; int v; } ints_def[] = {
	{"update_ms", 2000}, {"net_download", 100}, {"net_upload", 100}, {"proc_tree_auto_collapse", 0},
	{"detailed_pid", 0}, {"restore_detailed_pid", 0}, {"selected_pid", 0}, {"followed_pid", 0},
	{"selected_depth", 0}, {"proc_start", 0}, {"proc_selected", 0}, {"proc_last_selected", 0},
	{"proc_followed", 0},
	{0, 0}
};

/* strings: val is a kept string; bools and ints: num */
static Map strings, stringsTmp, bools, boolsTmp, ints, intsTmp;

static void cfg_defaults(void) {
	static int done;
	int i;
	if (done) return;
	done = 1;
	for (i = 0; strings_def[i][0]; i++) sset((char **)&map_add(&strings, strings_def[i][0])->val, strings_def[i][1]);
	for (i = 0; bools_def[i].name; i++) map_setn(&bools, bools_def[i].name, bools_def[i].v);
	for (i = 0; ints_def[i].name; i++) map_setn(&ints, ints_def[i].name, ints_def[i].v);
	vpush(cfg_available_batteries, xstrdup("Auto"));
	vpush(cfg_preset_list, xstrdup("cpu:0:default,mem:0:default,net:0:default,proc:0:default"));
	sset(&cfg_validError, "");
}

int cfg_ndescriptions(void) { int n = 0; while (descriptions[n][0]) n++; return n; }
const char *cfg_description(int i, int part) { return descriptions[i][part]; }

static int in_list(const char **l, const char *s) {
	for (; *l; l++) if (seq(*l, s)) return 1;
	return 0;
}

int cfg_isbool_key(const char *name) { cfg_defaults(); return map_has(&bools, name); }
int cfg_isint_key(const char *name) { cfg_defaults(); return map_has(&ints, name); }
int cfg_isstr_key(const char *name) { cfg_defaults(); return map_has(&strings, name); }

/* Config::getB and friends: .at(name), which throws for a name it does not
   know; here that is logged and false, 0 or "" given */
int cfg_getB(const char *name) {
	MapE *e;
	cfg_defaults();
	if (!(e = map_find(&bools, name))) { logger_error("Config::getB: no %s", name); return 0; }
	return (int)e->num;
}

int cfg_getI(const char *name) {
	MapE *e;
	cfg_defaults();
	if (!(e = map_find(&ints, name))) { logger_error("Config::getI: no %s", name); return 0; }
	return (int)e->num;
}

const char *cfg_getS(const char *name) {
	MapE *e;
	cfg_defaults();
	if (!(e = map_find(&strings, name))) { logger_error("Config::getS: no %s", name); return ""; }
	return e->val;
}

int cfg_locked(const char *name) {
	int i;
	if (!cfg_write_new) {
		for (i = 0; descriptions[i][0]; i++) if (seq(descriptions[i][0], name)) { cfg_write_new = 1; break; }
	}
	return locked;
}

void cfg_setB(const char *name, int value) {
	cfg_defaults();
	if (cfg_locked(name)) map_setn(&boolsTmp, name, value ? 1 : 0);
	else if (map_has(&bools, name)) map_setn(&bools, name, value ? 1 : 0);
	else logger_error("Config::set: no bool %s", name);
}

void cfg_setI(const char *name, int value) {
	cfg_defaults();
	if (cfg_locked(name)) map_setn(&intsTmp, name, value);
	else if (map_has(&ints, name)) map_setn(&ints, name, value);
	else logger_error("Config::set: no int %s", name);
}

void cfg_setS(const char *name, const char *value) {
	cfg_defaults();
	if (cfg_locked(name)) sset((char **)&map_add(&stringsTmp, name)->val, value);
	else if (map_has(&strings, name)) sset((char **)&map_find(&strings, name)->val, value);
	else logger_error("Config::set: no string %s", name);
}

char *cfg_get_config_dir(void) {
	char *config_dir = 0;
	const char *xdg = getenv("XDG_CONFIG_HOME"), *home;
	if (xdg) {
		if (file_exists(xdg)) config_dir = tcat(xdg, "/btop", (char *)0);
	}
	else if ((home = getenv("HOME"))) {
		if (file_exists(home)) config_dir = tcat(home, "/.config/btop", (char *)0);
	}
	if (config_dir) {
		if (file_exists(config_dir)) {
			if (is_dir(config_dir)) {
				if (access(config_dir, W_OK) == 0) return xstrdup(config_dir);
				fprintf(stderr, "\033[0;31mWarning: \033[0m`%s` is not writable\n", config_dir);
				if (access(config_dir, R_OK) == 0) {
					fprintf(stderr, "\033[0;31mWarning: \033[0mLogging is disabled, config changes are not persistent\n");
					return xstrdup(config_dir);
				}
			}
			else fprintf(stderr, "\033[0;31mWarning: \033[0m`%s` is not a directory\n", config_dir);
		}
		else {
			/* create_directories */
			char *p = ts(config_dir), *q;
			for (q = p + 1; *q; q++) {
				if (*q == '/') { *q = 0; mkdir(p, 0755); *q = '/'; }
			}
			if (mkdir(p, 0755) == 0 || is_dir(p)) return xstrdup(config_dir);
			fprintf(stderr, "\033[0;31mWarning: \033[0m`%s` could not be created: %s\n", config_dir, strerror(errno));
		}
	}
	else fprintf(stderr, "\033[0;31mWarning: \033[0mCould not determine config path: Make sure `$XDG_CONFIG_HOME` or `$HOME` is set\n");
	fprintf(stderr, "\033[0;31mWarning: \033[0mLogging is disabled, config changes are not persistent\n");
	return 0;
}

int cfg_presetsValid(const char *presets) {
	VecS new_presets, ps;
	int x = 0, i;
	memset(&new_presets, 0, sizeof new_presets);
	vpush(new_presets, xstrdup(cfg_preset_list.a[0]));
	ps = ssplit(presets, ' ');
	for (i = 0; i < ps.n; i++) {
		VecS boxes = ssplit(ps.a[i], ',');
		int y = 0, j;
		if (++x > 9) { sset(&cfg_validError, "Too many presets entered!"); goto bad; }
		for (j = 0; j < boxes.n; j++) {
			VecS vals = ssplit(boxes.a[j], ':');
			const char *err = 0;
			if (++y > 4) err = "Too many boxes entered for preset!";
			else if (vals.n != 3) err = "Malformatted preset in config value presets!";
			else if (!is_in(vals.a[0], "cpu", "mem", "net", "proc", "gpu0", "gpu1", "gpu2", "gpu3", "gpu4", "gpu5", (char *)0))
				err = "Invalid box name in config value presets!";
			else if (!is_in(vals.a[1], "0", "1", (char *)0)) err = "Invalid position value in config value presets!";
			else if (!in_list(cfg_valid_graph_symbols_def, vals.a[2])) err = "Invalid graph name in config value presets!";
			vfree(vals);
			if (err) { sset(&cfg_validError, err); vfree(boxes); goto bad; }
		}
		vfree(boxes);
		vpush(new_presets, xstrdup(ps.a[i]));
	}
	vfree(ps);
	vs_freeall(&cfg_preset_list);
	cfg_preset_list = new_presets;
	return 1;
bad:
	vfree(ps);
	vs_freeall(&new_presets);
	return 0;
}

int cfg_apply_preset(const char *preset) {
	Buf boxes;
	VecS bx = ssplit(preset, ',');
	int i, w, h;
	char *bs;
	memset(&boxes, 0, sizeof boxes);
	for (i = 0; i < bx.n; i++) {
		VecS vals = ssplit(bx.a[i], ':');
		b_cat(&boxes, vals.n ? vals.a[0] : "", " ", (char *)0);
		vfree(vals);
	}
	if (boxes.n) boxes.p[--boxes.n] = 0;
	bs = b_tmp(&boxes);
	b_free(&boxes);
	term_get_min_size(bs, &w, &h);
	if (term_width < w || term_height < h) { vfree(bx); return 0; }
	for (i = 0; i < bx.n; i++) {
		VecS vals = ssplit(bx.a[i], ':');
		if (vals.n >= 3) {
			if (seq(vals.a[0], "cpu")) cfg_setB("cpu_bottom", !seq(vals.a[1], "0"));
			else if (seq(vals.a[0], "mem")) cfg_setB("mem_below_net", !seq(vals.a[1], "0"));
			else if (seq(vals.a[0], "proc")) cfg_setB("proc_left", !seq(vals.a[1], "0"));
			if (sstarts(vals.a[0], "gpu")) cfg_setS("graph_symbol_gpu", vals.a[2]);
			else cfg_setS(tcat("graph_symbol_", vals.a[0], (char *)0), vals.a[2]);
		}
		vfree(vals);
	}
	vfree(bx);
	if (cfg_set_boxes(bs)) {
		cfg_setS("shown_boxes", bs);
		return 1;
	}
	return 0;
}

void cfg_lock(void) { locked = 1; }

int cfg_intValid(const char *name, const char *value) {
	int ok;
	i64 v = stoll_(value, &ok);
	if (!ok) { sset(&cfg_validError, "Invalid numerical value!"); return 0; }
	if (v > 2147483647LL || v < -2147483647LL - 1) { sset(&cfg_validError, "Value out of range!"); return 0; }
	if (seq(name, "update_ms") && v < 100) sset(&cfg_validError, "Config value update_ms set too low (<100).");
	else if (seq(name, "update_ms") && v > ONE_DAY_MILLIS) sset(&cfg_validError, tf("Config value update_ms set too high (>%d).", ONE_DAY_MILLIS));
	else if (seq(name, "proc_tree_auto_collapse") && v < 0) sset(&cfg_validError, "Config value proc_tree_auto_collapse must be >= 0.");
	else if (seq(name, "proc_tree_auto_collapse") && v > 10000) sset(&cfg_validError, "Config value proc_tree_auto_collapse set too high (>10000).");
	else return 1;
	return 0;
}

int cfg_validBoxSizes(const char *boxes) {
	int w, h;
	term_get_min_size(boxes, &w, &h);
	return term_width >= w && term_height >= h;
}

static int map_list_ok(const char *value, int first_isint) {
	VecS maps = ssplit(value, ' ');
	int i, good = 1;
	for (i = 0; i < maps.n && good; i++) {
		VecS sp = ssplit(maps.a[i], ':');
		if (sp.n != 2) good = 0;
		else if (first_isint ? !isint_(sp.a[0]) : !*sp.a[0]) good = 0;
		else if (!isint_(sp.a[1])) good = 0;
		vfree(sp);
	}
	vfree(maps);
	return good;
}

int cfg_stringValid(const char *name, const char *value) {
	int i;
	if (seq(name, "log_level")) {
		for (i = 0; i < 5; i++) if (seq(logger_log_levels[i], value)) break;
		if (i == 5) { sset(&cfg_validError, tcat("Invalid log_level: ", value, (char *)0)); return 0; }
		return 1;
	}
	else if (seq(name, "graph_symbol") && !in_list(cfg_valid_graph_symbols, value))
		sset(&cfg_validError, tcat("Invalid graph symbol identifier: ", value, (char *)0));
	else if (sstarts(name, "graph_symbol_") && (!seq(value, "default") && !in_list(cfg_valid_graph_symbols, value)))
		sset(&cfg_validError, tf("Invalid graph symbol identifier for %s: %s", name, value));
	else if (seq(name, "shown_boxes") && !global_init_conf) {
		if (!*value) sset(&cfg_validError, "No boxes selected!");
		else if (!cfg_validBoxSizes(value)) sset(&cfg_validError, "Terminal too small to display entered boxes!");
		else if (!cfg_set_boxes(value)) sset(&cfg_validError, "Invalid box name(s) in shown_boxes!");
		else return 1;
	}
	else if (seq(name, "presets") && !cfg_presetsValid(value)) return 0;
	else if (seq(name, "cpu_core_map")) {
		if (!map_list_ok(value, 1)) { sset(&cfg_validError, "Invalid formatting of cpu_core_map!"); return 0; }
		return 1;
	}
	else if (seq(name, "io_graph_speeds")) {
		if (!map_list_ok(value, 0)) { sset(&cfg_validError, "Invalid formatting of io_graph_speeds!"); return 0; }
		return 1;
	}
	else return 1;
	return 0;
}

char *cfg_getAsString(const char *name) {
	MapE *e;
	cfg_defaults();
	if ((e = map_find(&bools, name))) return ts(e->num ? "True" : "False");
	if ((e = map_find(&ints, name))) return titoa(e->num);
	if ((e = map_find(&strings, name))) return ts(e->val);
	return ts("");
}

void cfg_flip(const char *name) {
	cfg_defaults();
	if (cfg_locked(name)) {
		MapE *e = map_find(&boolsTmp, name);
		if (e) e->num = !e->num;
		else map_setn(&boolsTmp, name, !map_num(&bools, name));
	}
	else map_setn(&bools, name, !map_num(&bools, name));
}

void cfg_unlock(void) {
	MapE *e;
	if (!locked) return;
	if (proc_shown) {
		map_setn(&ints, "selected_pid", proc_selected_pid);
		sset((char **)&map_find(&strings, "selected_name")->val, proc_selected_name ? proc_selected_name : "");
		map_setn(&ints, "proc_start", proc_start);
		map_setn(&ints, "proc_selected", proc_selected);
		map_setn(&ints, "selected_depth", proc_selected_depth);
	}
	MAP_EACH(&stringsTmp, e) {
		MapE *d = map_find(&strings, e->key);
		if (d) sset((char **)&d->val, e->val);
	}
	map_clear(&stringsTmp, free);
	MAP_EACH(&intsTmp, e) if (map_has(&ints, e->key)) map_setn(&ints, e->key, e->num);
	map_clear(&intsTmp, 0);
	MAP_EACH(&boolsTmp, e) if (map_has(&bools, e->key)) map_setn(&bools, e->key, e->num);
	map_clear(&boolsTmp, 0);
	locked = 0;
}

int cfg_set_boxes(const char *boxes) {
	VecS nb = ssplit(boxes, ' ');
	int i;
	for (i = 0; i < nb.n; i++) if (!in_list(cfg_valid_boxes, nb.a[i])) { vfree(nb); return 0; }
	vs_freeall(&cfg_current_boxes);
	for (i = 0; i < nb.n; i++) vpush(cfg_current_boxes, xstrdup(nb.a[i]));
	vfree(nb);
	return 1;
}

int cfg_toggle_box(const char *box) {
	VecS old;
	Buf nb;
	int i, pos = vs_index(&cfg_current_boxes, box), w, h;
	char *s;
	memset(&old, 0, sizeof old);
	for (i = 0; i < cfg_current_boxes.n; i++) vpush(old, xstrdup(cfg_current_boxes.a[i]));
	if (pos == cfg_current_boxes.n) vpush(cfg_current_boxes, xstrdup(box));
	else {
		free(cfg_current_boxes.a[pos]);
		memmove(cfg_current_boxes.a + pos, cfg_current_boxes.a + pos + 1, (size_t)(cfg_current_boxes.n - pos - 1) * sizeof(char *));
		cfg_current_boxes.n--;
	}
	memset(&nb, 0, sizeof nb);
	for (i = 0; i < cfg_current_boxes.n; i++) b_cat(&nb, cfg_current_boxes.a[i], " ", (char *)0);
	if (nb.n) nb.p[--nb.n] = 0;
	s = b_tmp(&nb);
	b_free(&nb);
	term_get_min_size(s, &w, &h);
	if (term_width < w || term_height < h) {
		vs_freeall(&cfg_current_boxes);
		cfg_current_boxes = old;
		return 0;
	}
	vs_freeall(&old);
	cfg_setS("shown_boxes", s);
	return 1;
}

/* ---- reading the file as btop's ifstream does ---- */
typedef struct { const char *p; int i, n, eof; } Rd;
static int rd_peek(Rd *r) { if (r->i >= r->n) { r->eof = 1; return -1; } return (unsigned char)r->p[r->i]; }
static int rd_isws(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }
static void rd_ws(Rd *r) { while (r->i < r->n && rd_isws((unsigned char)r->p[r->i])) r->i++; if (r->i >= r->n) r->eof = 1; }
static void rd_ignore(Rd *r, int delim) {
	while (r->i < r->n) { if (r->p[r->i++] == delim) return; }
	r->eof = 1;
}
static char *rd_getline(Rd *r, int delim) {
	int s = r->i;
	while (r->i < r->n && r->p[r->i] != delim) r->i++;
	if (r->i >= r->n) { r->eof = 1; return tsn(r->p + s, r->i - s); }
	r->i++;
	return tsn(r->p + s, r->i - 1 - s);
}
static char *rd_word(Rd *r) {
	int s;
	rd_ws(r);
	s = r->i;
	while (r->i < r->n && !rd_isws((unsigned char)r->p[r->i])) r->i++;
	if (r->i >= r->n) r->eof = 1;
	return tsn(r->p + s, r->i - s);
}

void cfg_load(const char *conf_file, VecS *load_warnings) {
	FILE *f;
	Buf all;
	Rd r;
	char chunk[4096];
	size_t k;
	cfg_defaults();
	if (!conf_file || !*conf_file) return;
	if (!file_exists(conf_file)) { cfg_write_new = 1; return; }
	if (!(f = fopen(conf_file, "r"))) return;
	memset(&all, 0, sizeof all);
	while ((k = fread(chunk, 1, sizeof chunk, f)) > 0) b_addn(&all, chunk, (int)k);
	fclose(f);
	r.p = b_str(&all); r.i = 0; r.n = all.n; r.eof = 0;
	if (rd_peek(&r) != '#') cfg_write_new = 1;
	else {
		char *v = rd_getline(&r, '\n');
		if (!scontains(v, BTOP_VERSION)) cfg_write_new = 1;
	}
	while (!r.eof) {
		char *name, *value;
		int i, valid = 0;
		rd_ws(&r);
		if (rd_peek(&r) == '#') { rd_ignore(&r, '\n'); continue; }
		name = rd_getline(&r, '=');
		if (sends(name, " ")) name = trim(name, " ");
		for (i = 0; descriptions[i][0]; i++) if (seq(descriptions[i][0], name)) { valid = 1; break; }
		if (!valid) { rd_ignore(&r, '\n'); continue; }
		rd_ws(&r);
		if (map_has(&bools, name)) {
			value = rd_word(&r);
			if (!isbool(value)) vpush(*load_warnings, xstrdup(tcat("Got an invalid bool value for config name: ", name, (char *)0)));
			else map_setn(&bools, name, stobool(value));
		}
		else if (map_has(&ints, name)) {
			value = rd_word(&r);
			if (!isint_(value)) vpush(*load_warnings, xstrdup(tcat("Got an invalid integer value for config name: ", name, (char *)0)));
			else if (!cfg_intValid(name, value)) vpush(*load_warnings, xstrdup(cfg_validError));
			else map_setn(&ints, name, stoi_(value));
		}
		else if (map_has(&strings, name)) {
			if (rd_peek(&r) == '"') { r.i++; value = rd_getline(&r, '"'); }
			else value = rd_word(&r);
			if (!cfg_stringValid(name, value)) vpush(*load_warnings, xstrdup(cfg_validError));
			else sset((char **)&map_find(&strings, name)->val, value);
		}
		rd_ignore(&r, '\n');
	}
	b_free(&all);
	if (load_warnings->n) cfg_write_new = 1;
}

void cfg_write(void) {
	FILE *f;
	if (!cfg_conf_file || !*cfg_conf_file || !cfg_write_new) return;
	logger_debug("Writing new config file");
	if ((f = fopen(cfg_conf_file, "w"))) {
		fputs(cfg_current_config(), f);
		fclose(f);
	}
}

char *cfg_get_log_file(void) {
	const char *xdg = getenv("XDG_STATE_HOME"), *home;
	char *dir = 0, *p, *q;
	if (xdg) dir = ts(xdg);
	else if ((home = getenv("HOME"))) dir = tcat(home, "/.local/state", (char *)0);
	if (!dir) return 0;
	p = ts(dir);
	for (q = p + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(p, 0755); *q = '/'; }
	mkdir(p, 0755);
	if (!is_dir(dir)) return 0;
	return xstrdup(tcat(dir, "/btop.log", (char *)0));
}

char *cfg_current_config(void) {
	Buf b;
	int i;
	char *r;
	cfg_defaults();
	memset(&b, 0, sizeof b);
	b_f(&b, "#? Config file for btop v.%s\n", BTOP_VERSION);
	for (i = 0; descriptions[i][0]; i++) {
		const char *name = descriptions[i][0], *d = descriptions[i][1];
		MapE *e;
		b_add(&b, "\n");
		if (*d) b_cat(&b, d, "\n", (char *)0);
		b_cat(&b, name, " = ", (char *)0);
		if ((e = map_find(&strings, name))) b_cat(&b, "\"", (char *)e->val, "\"", (char *)0);
		else if ((e = map_find(&ints, name))) b_add(&b, titoa(e->num));
		else if ((e = map_find(&bools, name))) b_add(&b, e->num ? "true" : "false");
		b_add(&b, "\n");
	}
	r = b_tmp(&b);
	b_free(&b);
	return r;
}

void cfg_force_int(const char *name, int value) { cfg_defaults(); if (map_has(&ints, name)) map_setn(&ints, name, value); }
