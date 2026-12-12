/* b0_c.c -- B0's test, the C side: btop_tools, btop_theme and btop_config
   as translated, on b0_cases.h's inputs. b0_cxx.cpp prints the same from
   upstream btop's C++. Usage: b0_c THEMES_DIR SAMPLE.conf */
#include "../../src/btop.h"
#include "b0_cases.h"

/* what the boxes would set (btop_draw.cpp's values) */
int cpu_min_width = 60, cpu_min_height = 8, mem_min_width = 36, mem_min_height = 10;
int net_min_width = 36, net_min_height = 6, proc_min_width = 44, proc_min_height = 16;
int proc_shown, proc_selected_pid, proc_start, proc_selected, proc_selected_depth;
char *proc_selected_name;
int global_init_conf, global_resized;

static void p(const char *what, const char *s) { printf("%s [%s]\n", what, s); }

static void tools(void) {
	int i, j, w;
	for (i = 0; b0_strs[i]; i++) {
		const char *s = b0_strs[i];
		printf("ulen %d %d %d\n", i, ulen(s, 0), ulen(s, 1));
		p("ctl", replace_ascii_control(s, ' '));
		p("ltrim", ltrim(s, " "));
		p("rtrim", rtrim(s, " "));
		p("trim", trim(s, " "));
		p("trans", trans(s));
		p("repl", s_replace(s, "l", "LL"));
		printf("ic %d %d\n", s_contains_ic(s, "LLO"), s_contains_ic(s, ""));
		for (j = 0; b0_lens[j] >= 0; j++) {
			int x = b0_lens[j];
			p("ures", uresize(s, x, 0));
			p("uresw", uresize(s, x, 1));
			p("lures", luresize(s, x, 0));
			p("luresw", luresize(s, x, 1));
			for (w = 0; w < 8; w++) {
				int utf = w & 1, wide = (w >> 1) & 1, limit = (w >> 2) & 1;
				p("lj", ljust(s, x, utf, wide, limit));
				p("rj", rjust(s, x, utf, wide, limit));
				if (limit || x >= (int)strlen(s)) p("cj", cjust(s, x, utf, wide, limit));
			}
		}
		tmp_reset();
	}
	for (i = 0; i < (int)(sizeof b0_secs / sizeof b0_secs[0]); i++) {
		p("dhms", sec_to_dhms(b0_secs[i], 0, 0));
		p("dhms_nd", sec_to_dhms(b0_secs[i], 1, 0));
		p("dhms_ns", sec_to_dhms(b0_secs[i], 0, 1));
	}
	for (w = 0; w < 2; w++) {
		cfg_setB("base_10_sizes", w);
		for (i = 0; i < (int)(sizeof b0_nums / sizeof b0_nums[0]); i++) {
			int f;
			for (f = 0; f < 8; f++) {
				int start;
				for (start = 0; start < 3; start++) {
					unsigned long long v = b0_nums[i];
					p(tf("fh %s %d %d", tu64(v), f, start), floating_humanizer(v, f & 1, start, (f >> 1) & 1, (f >> 2) & 1));
				}
			}
		}
		tmp_reset();
	}
	cfg_setB("base_10_sizes", 0);
	for (i = 0; b0_colored[i]; i++) p("uncolor", fx_uncolor(b0_colored[i]));
	p("mv", tcat(mv_to(3, 4), mv_r(5), mv_l(6), mv_u(7), mv_d(8), (char *)0));
	for (i = 0; b0_hex[i]; i++) {
		p("hex", theme_hex_to_color(b0_hex[i], 0, "fg"));
		p("hex256", theme_hex_to_color(b0_hex[i], 1, "bg"));
	}
	for (i = -10; i < 270; i += 7) {
		p("dec", theme_dec_to_color(i, 255 - i, i / 2, 0, "fg"));
		p("dec256", theme_dec_to_color(i, 255 - i, i / 2, 1, "bg"));
		p("grey256", theme_dec_to_color(i, i, i, 1, "fg"));
	}
	{
		const char *sc[] = { "celsius", "fahrenheit", "kelvin", "rankine", "x", 0 };
		for (i = 0; sc[i]; i++) {
			i64 v;
			const char *u;
			celsius_to(37, sc[i], &v, &u);
			printf("celsius %s %s\n", titoa(v), u);
		}
	}
	tmp_reset();
}

static void themes(void) {
	int t, lc, bg, i, k;
	for (t = 0; t < theme_themes.n; t++) {
		const char *name = theme_themes.a[t];
		const char *slash = strrchr(name, '/');
		cfg_setS("color_theme", name);
		for (lc = 0; lc < 2; lc++) for (bg = 1; bg >= 0; bg--) {
			cfg_setB("lowcolor", lc);
			cfg_setB("theme_background", bg);
			theme_setTheme();
			printf("theme %s %d %d\n", slash ? slash + 1 : name, lc, bg);
			p("reset", Fx_reset);
			for (i = 0; b0_theme_names[i]; i++) {
				const int *d = theme_dec(b0_theme_names[i]);
				if (!seq(name, "TTY") || 1) printf("c %s [%s] %d %d %d\n", b0_theme_names[i], theme_c(b0_theme_names[i]),
					seq(name, "TTY") ? 0 : d[0], seq(name, "TTY") ? 0 : d[1], seq(name, "TTY") ? 0 : d[2]);
			}
			for (i = 0; b0_grads[i]; i++) {
				const char **g;
				if (seq(name, "TTY") && (seq(b0_grads[i], "proc") || seq(b0_grads[i], "proc_color"))) continue;
				g = theme_g(b0_grads[i]);
				printf("g %s", b0_grads[i]);
				for (k = 0; k < 101; k++) printf(" [%s]", g[k]);
				printf("\n");
			}
			tmp_reset();
		}
	}
	cfg_setS("color_theme", "Default");
	cfg_setB("lowcolor", 0);
	cfg_setB("theme_background", 1);
}

static void config(const char *sample) {
	VecS warn;
	int i;
	const char *keys[] = { "update_ms", "truecolor", "color_theme", "proc_sorting", "nope", "presets", "shown_boxes", "log_level", 0 };
	const char *sv[][2] = {
		{ "log_level", "DEBUG" }, { "log_level", "LOUD" }, { "graph_symbol", "tty" }, { "graph_symbol", "x" },
		{ "graph_symbol_cpu", "default" }, { "graph_symbol_mem", "dots" }, { "shown_boxes", "" },
		{ "shown_boxes", "cpu proc" }, { "shown_boxes", "cpu gpu0" }, { "cpu_core_map", "4:0 5:1" },
		{ "cpu_core_map", "4:x" }, { "io_graph_speeds", "/mnt:100 /:20" }, { "io_graph_speeds", ":3" },
		{ "clock_format", "%H" }, { 0, 0 }
	};
	const char *iv[][2] = { { "update_ms", "99" }, { "update_ms", "100" }, { "update_ms", "86400001" },
		{ "update_ms", "abc" }, { "proc_tree_auto_collapse", "-1" }, { "proc_tree_auto_collapse", "10001" },
		{ "net_download", "12x" }, { "update_ms", "99999999999" }, { 0, 0 } };
	printf("== default config\n%s", cfg_current_config());
	memset(&warn, 0, sizeof warn);
	cfg_load(sample, &warn);
	for (i = 0; i < warn.n; i++) printf("warning [%s]\n", warn.a[i]);
	printf("write_new %d\n", cfg_write_new);
	printf("== loaded config\n%s", cfg_current_config());
	for (i = 0; keys[i]; i++) p(tcat("as ", keys[i], (char *)0), cfg_getAsString(keys[i]));
	for (i = 0; sv[i][0]; i++) {
		sset(&cfg_validError, "");
		{
		int r = cfg_stringValid(sv[i][0], sv[i][1]);
		printf("stringValid %s %s %d [%s]\n", sv[i][0], sv[i][1], r, cfg_validError);
		}
	}
	for (i = 0; iv[i][0]; i++) {
		sset(&cfg_validError, "");
		{
		int r = cfg_intValid(iv[i][0], iv[i][1]);
		printf("intValid %s %s %d [%s]\n", iv[i][0], iv[i][1], r, cfg_validError);
		}
	}
	for (i = 0; b0_presets[i]; i++) {
		int k, r;
		sset(&cfg_validError, "");
		r = cfg_presetsValid(b0_presets[i]);
		printf("presets [%s] %d [%s]", b0_presets[i], r, cfg_validError);
		for (k = 0; k < cfg_preset_list.n; k++) printf(" <%s>", cfg_preset_list.a[k]);
		printf("\n");
	}
	cfg_lock();
	cfg_setB("proc_tree", 1);
	cfg_flip("proc_tree");
	cfg_flip("mem_graphs");
	cfg_setI("update_ms", 1500);
	cfg_setS("proc_sorting", "memory");
	printf("locked %d %d %d %s\n", cfg_getB("proc_tree"), cfg_getB("mem_graphs"), cfg_getI("update_ms"), cfg_getS("proc_sorting"));
	cfg_unlock();
	printf("unlocked %d %d %d %s\n", cfg_getB("proc_tree"), cfg_getB("mem_graphs"), cfg_getI("update_ms"), cfg_getS("proc_sorting"));
	{ int r = cfg_apply_preset("cpu:1:braille,proc:0:tty"); printf("apply %d", r); }
	for (i = 0; i < cfg_current_boxes.n; i++) printf(" %s", cfg_current_boxes.a[i]);
	printf(" | %s %d %s %s\n", cfg_getS("shown_boxes"), cfg_getB("cpu_bottom"), cfg_getS("graph_symbol_cpu"), cfg_getS("graph_symbol_proc"));
	{ int r = cfg_toggle_box("mem"); printf("toggle %d %s\n", r, cfg_getS("shown_boxes")); }
	{ int r = cfg_toggle_box("cpu"); printf("toggle %d %s\n", r, cfg_getS("shown_boxes")); }
	printf("== final config\n%s", cfg_current_config());
}

int main(int argc, char **argv) {
	if (argc < 3) { fprintf(stderr, "usage: b0_c THEMES_DIR SAMPLE.conf\n"); return 2; }
	term_width = 120;
	term_height = 40;
	sset(&theme_dir, argv[1]);
	tools();
	theme_updateThemes();
	themes();
	config(argv[2]);
	return 0;
}
