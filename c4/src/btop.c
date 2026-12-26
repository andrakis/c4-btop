/* btop.c -- btop's src/btop.cpp, main.cpp and btop_cli.cpp in C.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   One thread. btop's runner thread collects and draws while the main thread
   reads keys; here Runner::run does that work at once, and returns when the
   frame is written. Its locks and semaphore go with the thread.

   For the tests (and nothing else): BTOP_SIZE=ROWSxCOLS and BTOP_TIME=SECONDS
   fix the size and the clock (btop_tools.c), BTOP_KEYS=FILE reads keys from
   a file (btop_input.c), BTOP_FRAMES=N quits after N updates, and
   BTOP_NOTTY=1 draws without a terminal (standard output a file). */
#include "btop.h"
#include <signal.h>
#include <unistd.h>
#include <locale.h>
#include <sys/stat.h>

char *global_overlay, *global_clock, *global_exit_error_msg, *global_banner;
const char *global_fg_white = "\x1b[1;97m", *global_fg_green = "\x1b[1;92m", *global_fg_red = "\x1b[1;91m";
int global_quitting, global_thread_exception, global_resized, global_init_conf;
int global_should_quit, global_should_sleep, global_reload_conf, global_debug;
u64 global_start_time;
int global_real_uid, global_set_uid;

int runner_stopping, runner_redraw, runner_pause_output, runner_active, runner_coreNum_reset;

static int frames_left = -1;

/* BTOP_TRACE: where the program is, a line on standard error (debugging) */
void tr(const char *what) {
	static int on = -1;
	if (on < 0) on = getenv("BTOP_TRACE") != 0;
	if (on) { write(2, "btop: ", 6); write(2, what, strlen(what)); write(2, "\n", 1); }
}

typedef struct {
	int debug, force_utf, low_color, force_tty, preset, updates;   /* force_tty, preset, updates: -1 unset */
	char *config_file, *filter, *themes_dir;
} Cli;

static void out_s(const char *s) { fputs(s, stdout); }

/* ---- the CLI (btop_cli.cpp) ---- */
static void cli_version(void) { printf("btop version: \033[1m%s\033[0m\n", BTOP_VERSION); }
static void cli_error(const char *msg) { printf("\033[1;31merror:\033[0m %s\n\n", msg); }
static void cli_usage(void) { printf("\033[1;4mUsage:\033[0m \033[1mbtop\033[0m [OPTIONS]\n\n"); }
static void cli_help_hint(void) { printf("For more information, try '\033[1m--help\033[0m'\n"); }
static void cli_help(void) {
	printf("\033[1;4mOptions:\033[0m\n"
		"  \033[1m-c, --config\033[0m <file>     Path to a config file\n"
		"  \033[1m-d, --debug\033[0m             Start in debug mode with additional logs and metrics\n"
		"  \033[1m-f, --filter\033[0m <filter>   Set an initial process filter\n"
		"  \033[1m    --force-utf\033[0m         Override automatic UTF locale detection\n"
		"  \033[1m-l, --low-color\033[0m         Disable true color, 256 colors only\n"
		"  \033[1m-p, --preset\033[0m <id>       Start with a preset (0-9)\n"
		"  \033[1m-t, --tty\033[0m               Force tty mode with ANSI graph symbols and 16 colors only\n"
		"  \033[1m    --themes-dir\033[0m <dir>  Path to a custom themes directory\n"
		"  \033[1m    --no-tty\033[0m            Force disable tty mode\n"
		"  \033[1m-u, --update\033[0m <ms>       Set an initial update rate in milliseconds\n"
		"  \033[1m    --default-config\033[0m    Print default config to standard output\n"
		"  \033[1m-h, --help\033[0m              Show this help message and exit\n"
		"  \033[1m-V, --version\033[0m           Show a version message and exit (more with --version)\n");
}

/* 0 to go on; else the exit code + 1 */
static int cli_parse(int argc, char **argv, Cli *cli) {
	int i;
	memset(cli, 0, sizeof *cli);
	cli->force_tty = cli->preset = cli->updates = -1;
	for (i = 1; i < argc; i++) {
		const char *arg = argv[i];
		if (seq(arg, "--default-config")) { out_s(cfg_current_config()); return 1; }
		if (seq(arg, "-h") || seq(arg, "--help")) { cli_usage(); cli_help(); return 1; }
		if (seq(arg, "-v") || seq(arg, "-V")) { cli_version(); return 1; }
		if (seq(arg, "--version")) {
			cli_version();
			printf("Compiled with: c4lc (C4IX), translated to C from btop's C++\n");
			return 1;
		}
		if (seq(arg, "-d") || seq(arg, "--debug")) { cli->debug = 1; continue; }
		if (seq(arg, "--force-utf")) { cli->force_utf = 1; continue; }
		if (seq(arg, "-l") || seq(arg, "--low-color")) { cli->low_color = 1; continue; }
		if (seq(arg, "-t") || seq(arg, "--tty") || seq(arg, "--no-tty")) {
			if (cli->force_tty != -1) { cli_error("tty mode can't be set twice"); return 2; }
			cli->force_tty = !seq(arg, "--no-tty");
			continue;
		}
		if (seq(arg, "-c") || seq(arg, "--config")) {
			if (++i == argc) { cli_error("Config requires an argument"); return 2; }
			if (is_dir(argv[i])) { cli_error("Config file can't be a directory"); return 2; }
			cli->config_file = argv[i];
			continue;
		}
		if (seq(arg, "-f") || seq(arg, "--filter")) {
			if (++i == argc) { cli_error("Filter requires an argument"); return 2; }
			cli->filter = argv[i];
			continue;
		}
		if (seq(arg, "-p") || seq(arg, "--preset")) {
			int ok;
			i64 v;
			if (++i == argc) { cli_error("Preset requires an argument"); return 2; }
			v = stoll_(argv[i], &ok);
			if (!ok) { cli_error("Preset must be a positive number"); return 2; }
			cli->preset = (int)clampll(v, 0, 9);
			continue;
		}
		if (seq(arg, "--themes-dir")) {
			if (++i == argc) { cli_error("Themes directory requires an argument"); return 2; }
			if (!is_dir(argv[i])) { cli_error("Themes directory does not exist or is not a directory"); return 2; }
			cli->themes_dir = argv[i];
			continue;
		}
		if (seq(arg, "-u") || seq(arg, "--update")) {
			int ok;
			i64 v;
			if (++i == argc) { cli_error("Update requires an argument"); return 2; }
			v = stoll_(argv[i], &ok);
			if (!ok) { cli_error("Update must be a positive number"); return 2; }
			cli->updates = (int)(v < 100 ? 100 : v);
			continue;
		}
		cli_error(tf("Unknown argument '\033[33m%s\033[0m'", arg));
		return 2;
	}
	return 0;
}

/* ---- resizing ---- */
void term_resize(int force) {
	static int resizing;
	static const char *all_boxes[5] = { "", "cpu", "mem", "net", "proc" };
	int refreshed, minWidth, minHeight;
	const char *boxes;
	if (input_polling) { global_resized = 1; return; }
	if (resizing) return;
	refreshed = term_refresh(1);
	if (refreshed || force) { if (force && refreshed) force = 0; }
	else return;
	resizing = 1;
	global_resized = 1;
	term_refresh(0);
	cfg_unlock();
	boxes = ts(cfg_getS("shown_boxes"));
	term_get_min_size(boxes, &minWidth, &minHeight);
	while (!force || (term_width < minWidth || term_height < minHeight)) {
		sleep_ms(100);
		if (term_width < minWidth || term_height < minHeight) {
			int width = term_width, height = term_height, got_key = 0;
			out_s(term_clear);
			out_s(tcat(global_fg_white, mv_to((height / 2) - 2, (width / 2) - 11), "Terminal size too small:",
				mv_to((height / 2) - 1, (width / 2) - 10), " Width = ", width < minWidth ? global_fg_red : global_fg_green, titoa(width),
				" ", global_fg_white, "Height = ", height < minHeight ? global_fg_red : global_fg_green, titoa(height),
				mv_to((height / 2) + 1, (width / 2) - 12), global_fg_white, "Needed for current config:",
				mv_to((height / 2) + 2, (width / 2) - 10), "Width = ", titoa(minWidth), " Height = ", titoa(minHeight), (char *)0));
			fflush(stdout);
			for (; !term_refresh(0) && !got_key; got_key = input_poll(10));
			if (got_key) {
				char *key = input_get();
				if (seq(key, "q")) clean_quit(0);
				else if (strlen(key) == 1 && isint_(key)) {
					int intKey = atoi(key);
					if (intKey > 0 && intKey < 5) {
						cfg_current_preset = -1;
						cfg_toggle_box(all_boxes[intKey]);
						boxes = ts(cfg_getS("shown_boxes"));
					}
				}
			}
			term_get_min_size(boxes, &minWidth, &minHeight);
		}
		else if (!term_refresh(0)) break;
	}
	resizing = 0;
}

/* ---- quitting ---- */
void clean_quit(int sig) {
	if (global_quitting) return;
	global_quitting = 1;
	if (cfg_getB("save_config_on_exit")) cfg_write();
	if (term_initialized) term_restore();
	if (global_exit_error_msg && *global_exit_error_msg) {
		sig = 1;
		logger_error("%s", global_exit_error_msg);
		fprintf(stderr, "%sERROR: %s%s%s\n", global_fg_red, global_fg_white, global_exit_error_msg, Fx_reset ? Fx_reset : "");
	}
	logger_info("Quitting! Runtime: %s", sec_to_dhms(time_s() - global_start_time, 0, 0));
	fflush(stdout);
	_exit(sig != -1 ? sig : 0);
}

static void sleep_(void) {
	runner_stopping = 0;
	term_restore();
	raise(SIGSTOP);
}

static void resume_(void) {
	term_init();
	term_resize(1);
}

static void signal_handler(int sig) {
	switch (sig) {
	case SIGINT: global_should_quit = 1; break;
	case SIGTSTP: global_should_sleep = 1; break;
	case SIGCONT: global_resized = 1; break;
	case SIGWINCH: global_resized = 1; break;
	case SIGUSR2: global_reload_conf = 1; break;
	}
	signal(sig, signal_handler);
}

/* ---- the config ---- */
static void init_config(int low_color, const char *filter) {
	static int first_init = 1;
	static char *log_level;
	VecS load_warnings;
	int i;
	global_init_conf = 1;
	memset(&load_warnings, 0, sizeof load_warnings);
	cfg_load(cfg_conf_file, &load_warnings);
	cfg_setB("lowcolor", low_color ? 1 : !cfg_getB("truecolor"));
	if (global_debug && first_init) {
		logger_set_log_level(LOG_DEBUG);
		logger_debug("Running in DEBUG mode!");
	}
	else logger_set_log_level_s(cfg_getS("log_level"));
	if (filter) cfg_setS("proc_filter", filter);
	if (!log_level || !seq(log_level, cfg_getS("log_level"))) {
		sset(&log_level, cfg_getS("log_level"));
		logger_info("Logger set to %s", global_debug ? "DEBUG" : log_level);
	}
	for (i = 0; i < load_warnings.n; i++) logger_warning("%s", load_warnings.a[i]);
	vs_freeall(&load_warnings);
	first_init = 0;
	global_init_conf = 0;
}

/* ---- the runner ---- */
typedef struct { const char *box; int no_update, force_redraw, background_update; char *overlay, *clock; } runner_conf;

static void runner_work(runner_conf *conf) {
	static Buf output;
	static char *empty_bg;
	int all = seq(conf->box, "all");
	b_clear(&output);
	if (runner_stopping || global_resized) return;
	runner_active = 1;
	if (vm_mode) vm_collect(conf->no_update);   /* vmtop: every box's numbers, read once */
	if ((all && vs_contains(&cfg_current_boxes, "cpu")) || seq(conf->box, "cpu")) {
		cpu_info *cpu;
		tr("cpu collect");
		cpu = cpu_collect(conf->no_update);
		tr("cpu draw");
		if (runner_coreNum_reset) {
			runner_coreNum_reset = 0;
			cpu_update_core_mapping();
			global_resized = 1;
			runner_active = 0;
			return;
		}
		if (!runner_pause_output) b_add(&output, cpu_draw(cpu, conf->force_redraw, conf->no_update));
	}
	if ((all && vs_contains(&cfg_current_boxes, "mem")) || seq(conf->box, "mem")) {
		mem_info *mem;
		tr("mem collect");
		mem = mem_collect(conf->no_update);
		tr("mem draw");
		if (!runner_pause_output) b_add(&output, mem_draw(mem, conf->force_redraw, conf->no_update));
	}
	if ((all && vs_contains(&cfg_current_boxes, "net")) || seq(conf->box, "net")) {
		net_info *net;
		tr("net collect");
		net = net_collect(conf->no_update);
		tr("net draw");
		if (!runner_pause_output) b_add(&output, net_draw(net, conf->force_redraw, conf->no_update));
	}
	if ((all && vs_contains(&cfg_current_boxes, "proc")) || seq(conf->box, "proc")) {
		VecProc *proc;
		tr("proc collect");
		proc = proc_collect(conf->no_update);
		tr("proc draw");
		if (!runner_pause_output) b_add(&output, proc_draw(proc, conf->force_redraw, conf->no_update));
	}
	if (vm_mode && vm_shown && proc_shown && (all || seq(conf->box, "proc")) && !runner_pause_output)
		b_add(&output, vm_draw(conf->force_redraw, conf->no_update));
	runner_active = 0;
	tr("drawn");
	if (runner_stopping) return;
	if (runner_redraw || conf->force_redraw) {
		sset(&empty_bg, "");
		runner_redraw = 0;
	}
	if (!runner_pause_output) b_add(&output, conf->clock);
	if (*conf->overlay && !conf->background_update) runner_pause_output = 1;
	if (!output.n && !runner_pause_output) {
		if (!empty_bg || !*empty_bg) {
			const int x = term_width / 2 - 10, y = term_height / 2 - 10;
			b_add(&output, term_clear);
			sset(&empty_bg, tcat(draw_banner_gen(y, 0, 1, 0),
				mv_to(y + 6, x), theme_c("title"), Fx_b, "No boxes shown!",
				mv_to(y + 8, x), theme_c("hi_fg"), "1 ", theme_c("main_fg"), "| Show CPU box",
				mv_to(y + 9, x), theme_c("hi_fg"), "2 ", theme_c("main_fg"), "| Show MEM box",
				mv_to(y + 10, x), theme_c("hi_fg"), "3 ", theme_c("main_fg"), "| Show NET box",
				mv_to(y + 11, x), theme_c("hi_fg"), "4 ", theme_c("main_fg"), "| Show PROC box",
				mv_to(y + 12, x - 2), theme_c("hi_fg"), "5-0 ", theme_c("main_fg"), "| Show GPU boxes",
				mv_to(y + 13, x - 2), theme_c("hi_fg"), "esc ", theme_c("main_fg"), "| Show menu",
				mv_to(y + 14, x), theme_c("hi_fg"), "q ", theme_c("main_fg"), "| Quit", (char *)0));
		}
		b_add(&output, empty_bg);
	}
	{
		const int term_sync = cfg_getB("terminal_sync");
		if (term_sync) out_s(term_sync_start);
		if (!*conf->overlay) fwrite(output.p ? output.p : "", 1, (size_t)output.n, stdout);
		else {
			if (output.n) out_s(tcat(Fx_ub, theme_c("inactive_fg"), fx_uncolor(b_str(&output)), (char *)0));
			out_s(conf->overlay);
		}
		if (term_sync) out_s(term_sync_end);
		fflush(stdout);
	}
}

void runner_run(const char *box, int no_update, int force_redraw) {
	if (runner_stopping || global_resized) return;
	if (seq(box, "overlay")) {
		const int term_sync = cfg_getB("terminal_sync");
		if (term_sync) out_s(term_sync_start);
		out_s(global_overlay ? global_overlay : "");
		if (term_sync) out_s(term_sync_end);
		fflush(stdout);
	}
	else if (seq(box, "clock")) {
		const int term_sync = cfg_getB("terminal_sync");
		if (term_sync) out_s(term_sync_start);
		out_s(global_clock ? global_clock : "");
		if (term_sync) out_s(term_sync_end);
		fflush(stdout);
	}
	else {
		runner_conf conf;
		cfg_unlock();
		cfg_lock();
		conf.box = box;
		conf.no_update = no_update;
		conf.force_redraw = force_redraw;
		conf.background_update = !cfg_getB("tty_mode") && cfg_getB("background_update");
		conf.overlay = ts(global_overlay ? global_overlay : "");
		conf.clock = ts(global_clock ? global_clock : "");
		if (menu_active && !conf.background_update) sset(&global_overlay, "");
		runner_work(&conf);
		if (seq(box, "all") && frames_left > 0 && --frames_left == 0) global_should_quit = 1;
	}
}

/* /dev/tty... is a text console's, which upstream takes for Linux's: 16
   colours and ASCII. C4IX's libc names every terminal that is no pty
   /dev/tty: its console (a character device: the c4pc console draws 16
   colours and CP437) and the desktop Terminal's pipes, which have a window
   size and draw 256 colours and UTF-8 (src/winkit/textgrid.c in c4). Only
   the console is a real tty there */
static int real_tty(void) {
#ifdef __C4IX__
	struct stat st;
	if (fstat(0, &st) == 0 && S_ISFIFO(st.st_mode)) return 0;
#endif
	return 1;
}

static void configure_tty_mode(int force_tty) {
	if (force_tty != -1) {
		cfg_setB("tty_mode", force_tty);
		logger_debug("TTY mode set via command line");
	}
	else if (cfg_getB("force_tty")) {
		cfg_setB("tty_mode", 1);
		logger_debug("TTY mode set via config");
	}
	else if (term_current_tty && sstarts(term_current_tty, "/dev/tty") && real_tty()) {
		cfg_setB("tty_mode", 1);
		logger_debug("Auto detect real TTY");
	}
	logger_debug("TTY mode enabled: %d", cfg_getB("tty_mode"));
}

static int utf8_name(const char *s) {
	char *u;
	if (!s) return 0;
	u = tupper(s_replace(s, "-", ""));
	return sends(u, "UTF8");
}

int main(int argc, char **argv) {
	Cli cli;
	int r, t_count;
	u64 update_ms, future_time;
	const char *fr = getenv("BTOP_FRAMES");
	global_start_time = time_s();
	global_real_uid = global_set_uid = (int)getuid();
	if (fr && *fr) frames_left = atoi(fr);
	/* vmtop: run as vmtop (a link to btop), or btop --vm */
	{
		const char *base = strrchr(argv[0], '/') ? strrchr(argv[0], '/') + 1 : argv[0];
		int i, j;
		if (sstarts(base, "vmtop")) vm_mode = 1;
		for (i = j = 1; i < argc; i++) {
			if (seq(argv[i], "--vm")) vm_mode = 1;
			else argv[j++] = argv[i];
		}
		argc = j;
		argv[argc] = 0;
		if (vm_mode && !vm_init()) {
			fprintf(stderr, "%s\n", global_exit_error_msg);
			return 1;
		}
	}
	r = cli_parse(argc, argv, &cli);
	if (r) {
		if (r == 2) { cli_usage(); cli_help_hint(); }
		return r - 1;
	}
	tr("cli parsed");
	global_debug = cli.debug;
	{
		char *config_dir = cfg_get_config_dir();
		if (cli.config_file) sset(&cfg_conf_file, cli.config_file);
		else if (config_dir) {
			char *log_file;
			sset(&cfg_conf_dir, config_dir);
			sset(&cfg_conf_file, tcat(config_dir, "/btop.conf", (char *)0));
			if ((log_file = cfg_get_log_file())) logger_init(log_file);
			sset(&theme_user_dir, tcat(config_dir, "/themes", (char *)0));
			if (!is_dir(theme_user_dir) && mkdir(theme_user_dir, 0755) != 0) {
				sset(&theme_user_dir, "");
				logger_warning("Failed to create user theme directory");
			}
		}
	}
	/* the themes beside the binary, else the usual places (no /proc/self/exe
	   needed: C4IX's ports put them in /usr/share/btop/themes) */
	if (is_dir("/usr/local/share/btop/themes") && access("/usr/local/share/btop/themes", R_OK) != -1) sset(&theme_dir, "/usr/local/share/btop/themes");
	else if (is_dir("/usr/share/btop/themes") && access("/usr/share/btop/themes", R_OK) != -1) sset(&theme_dir, "/usr/share/btop/themes");
	if (cli.themes_dir) {
		sset(&theme_custom_dir, cli.themes_dir);
		logger_info("Using custom themes directory: %s", theme_custom_dir);
	}
	tr("dirs set");
	init_config(cli.low_color, cli.filter);
	tr("config read");

	/* a UTF-8 locale: btop asks setlocale and the environment. C4IX has no
	   locales and draws UTF-8 over ssh, so there it is UTF-8 unless the
	   environment names something else (decision 3 of plan-btop.md) */
	{
		const char *l = setlocale(LC_ALL, "");
		const char *env[3] = { "LANG", "LC_ALL", "LC_CTYPE" };
		int found = (l && !strchr(l, ';') && utf8_name(l)), i, named = 0;
		for (i = 0; i < 3 && !found; i++) {
			const char *v = getenv(env[i]);
			if (v && *v) named = 1;
			if (v && utf8_name(v)) found = 1;
		}
#ifdef __C4IX__
		if (!found && !named) found = 1;
#endif
		if (!found && cli.force_utf) logger_warning("No UTF-8 locale detected! Forcing start with --force-utf argument.");
		else if (!found) {
			sset(&global_exit_error_msg, "No UTF-8 locale detected!\nUse --force-utf argument to force start if you're sure your terminal can handle it.");
			clean_quit(1);
		}
	}

	if (getenv("BTOP_NOTTY") && *getenv("BTOP_NOTTY")) {
		term_initialized = 1;
		sset(&term_current_tty, "unknown");
		term_refresh(0);
		fputs(term_alt_screen, stdout);
		fputs(term_hide_cursor, stdout);
		fputs(!cfg_getB("disable_mouse") ? term_mouse_on : term_mouse_off, stdout);
	}
	else if (!term_init()) {
		sset(&global_exit_error_msg, "No tty detected!\nbtop++ needs an interactive shell to run.");
		clean_quit(1);
	}
	if (!seq(term_current_tty, "unknown")) logger_info("Running on %s", term_current_tty);
	configure_tty_mode(cli.force_tty);
	tr("terminal ready");

	t_count = 0;
	while (term_width <= 0 || term_width > 10000 || term_height <= 0 || term_height > 10000) {
		sleep_ms(10);
		term_refresh(0);
		if (++t_count == 100) {
			sset(&global_exit_error_msg, "Failed to get size of terminal!");
			clean_quit(1);
		}
	}

	shared_init();
	tr("collector ready");

	if (!cfg_set_boxes(cfg_getS("shown_boxes"))) {
		cfg_set_boxes("cpu mem net proc");
		cfg_setS("shown_boxes", "cpu mem net proc");
	}
	theme_updateThemes();
	theme_setTheme();
	tr("theme set");

	signal(SIGINT, signal_handler);
	signal(SIGTSTP, signal_handler);
	signal(SIGCONT, signal_handler);
	signal(SIGWINCH, signal_handler);
	signal(SIGUSR2, signal_handler);

	cfg_presetsValid(cfg_getS("presets"));
	if (cli.preset >= 0) {
		cfg_current_preset = mini(cli.preset, cfg_preset_list.n - 1);
		cfg_apply_preset(cfg_preset_list.a[cfg_current_preset]);
	}
	{
		int x, y;
		term_get_min_size(cfg_getS("shown_boxes"), &x, &y);
		if (term_height < y || term_width < x) {
			term_resize(1);
			global_resized = 0;
		}
	}
	draw_calcSizes();
	tr("sizes calculated");
	{
		const int term_sync = cfg_getB("terminal_sync");
		if (term_sync) out_s(term_sync_start);
		out_s(cpu_box ? cpu_box : ""); out_s(mem_box ? mem_box : ""); out_s(net_box ? net_box : ""); out_s(proc_box ? proc_box : "");
		if (vm_mode) out_s(vm_box ? vm_box : "");
		if (term_sync) out_s(term_sync_end);
		fflush(stdout);
	}

	if (cli.updates != -1) cfg_setI("update_ms", cli.updates);
	update_ms = (u64)cfg_getI("update_ms");
	future_time = time_ms();

	for (;;) {
		u64 current_time;
		tmp_reset();
		if (global_thread_exception) clean_quit(1);
		else if (global_should_quit) clean_quit(0);
		else if (global_should_sleep) { global_should_sleep = 0; sleep_(); resume_(); }
		else if (global_reload_conf) {
			global_reload_conf = 0;
			cfg_unlock();
			init_config(cli.low_color, cli.filter);
			theme_updateThemes();
			theme_setTheme();
			draw_banner_gen(0, 0, 0, 1);
			global_resized = 1;
		}
		term_resize(global_resized);
		if (global_resized) {
			draw_calcSizes();
			draw_update_clock(1);
			global_resized = 0;
			if (menu_active) menu_process("");
			else runner_run("all", 1, 1);
		}
		if (draw_update_clock(0) && !menu_active) runner_run("clock", 0, 0);
		if (time_ms() >= future_time && !global_resized) {
			runner_run("all", 0, 0);
			update_ms = (u64)cfg_getI("update_ms");
			future_time = time_ms() + update_ms;
		}
		for (current_time = time_ms(); current_time < future_time; current_time = time_ms()) {
			if (update_ms != (u64)cfg_getI("update_ms")) {
				update_ms = (u64)cfg_getI("update_ms");
				future_time = time_ms() + update_ms;
			}
			else if (future_time - current_time > update_ms) future_time = current_time;
			else if (input_poll(future_time - current_time < 1000 ? future_time - current_time : 1000)) {
				char *key;
				if (!runner_active) cfg_unlock();
				key = input_get();
				if (menu_active) menu_process(key);
				else input_process(key);
				if (global_should_quit || global_resized) break;
			}
			else break;
			if (global_should_quit) break;
		}
		/* fixed time (tests): the update loop has no clock to wait on */
		if (getenv("BTOP_TIME") && *getenv("BTOP_TIME")) future_time = time_ms();
	}
	return 0;
}
