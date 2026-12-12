// b0_cxx.cpp -- B0's test, the reference side: upstream btop's own
// btop_tools.cpp, btop_theme.cpp, btop_config.cpp and btop_log.cpp, linked
// with stubs for the rest of btop, printing what b0_c.c prints.
// Usage: b0_cxx THEMES_DIR SAMPLE.conf
#include <cstdio>
#include <cstring>
#include <string>
#include "btop_config.hpp"
#include "btop_shared.hpp"
#include "btop_theme.hpp"
#include "btop_tools.hpp"
#include "btop_input.hpp"
#include "b0_cases.h"

using namespace std;

// ---- stubs for what the four units use from the rest of btop ----
namespace Global {
	const string Version = "1.4.8";
	atomic<bool> init_conf(false), resized(false), quitting(false);
	string exit_error_msg;
	uid_t real_uid, set_uid;
}
namespace Runner { Tools::atomic_waiting_lock active; }
namespace Cpu { int min_width = 60, min_height = 8; }
namespace Mem { int min_width = 36, min_height = 10; }
namespace Net { int min_width = 36, min_height = 6; }
namespace Proc {
	int min_width = 44, min_height = 16;
	bool shown;
	int selected_pid, start, selected, selected_depth;
	string selected_name;
}
void clean_quit(int) { exit(1); }

// btop's uresize(wide) can leave 0 bytes in a string; C strings cannot hold
// them, so they are dropped here (b0_c.c's translation leaves them out)
static string nz(string s) { s.erase(std::remove(s.begin(), s.end(), '\0'), s.end()); return s; }
static void p(const string& what, const string& s) { printf("%s [%s]\n", what.c_str(), nz(s).c_str()); }

static void tools() {
	using namespace Tools;
	for (int i = 0; b0_strs[i]; i++) {
		string s = b0_strs[i];
		printf("ulen %d %d %d\n", i, (int)ulen(s), (int)ulen(s, true));
		p("ctl", replace_ascii_control(s, ' '));
		p("ltrim", string(ltrim(s, " ")));
		p("rtrim", string(rtrim(s, " ")));
		p("trim", string(trim(s, " ")));
		p("trans", trans(s));
		p("repl", s_replace(s, "l", "LL"));
		printf("ic %d %d\n", (int)s_contains_ic(s, "LLO"), (int)s_contains_ic(s, ""));
		for (int j = 0; b0_lens[j] >= 0; j++) {
			int x = b0_lens[j];
			p("ures", uresize(s, x, false));
			p("uresw", uresize(s, x, true));
			p("lures", luresize(s, x, false));
			p("luresw", luresize(s, x, true));
			for (int w = 0; w < 8; w++) {
				bool utf = w & 1, wide = (w >> 1) & 1, limit = (w >> 2) & 1;
				p("lj", ljust(s, x, utf, wide, limit));
				p("rj", rjust(s, x, utf, wide, limit));
				if (limit or x >= (int)s.size()) p("cj", cjust(s, x, utf, wide, limit));
			}
		}
	}
	for (auto v : b0_secs) {
		p("dhms", sec_to_dhms(v, false, false));
		p("dhms_nd", sec_to_dhms(v, true, false));
		p("dhms_ns", sec_to_dhms(v, false, true));
	}
	for (int w = 0; w < 2; w++) {
		Config::set("base_10_sizes", (bool)w);
		for (auto v : b0_nums) {
			for (int f = 0; f < 8; f++) {
				for (int start = 0; start < 3; start++) {
					char hd[80];
					snprintf(hd, sizeof hd, "fh %llu %d %d", v, f, start);
					p(hd, floating_humanizer(v, f & 1, start, (f >> 1) & 1, (f >> 2) & 1));
				}
			}
		}
	}
	Config::set("base_10_sizes", false);
	for (int i = 0; b0_colored[i]; i++) p("uncolor", Fx::uncolor(b0_colored[i]));
	p("mv", Mv::to(3, 4) + Mv::r(5) + Mv::l(6) + Mv::u(7) + Mv::d(8));
	for (int i = 0; b0_hex[i]; i++) {
		p("hex", Theme::hex_to_color(b0_hex[i], false, "fg"));
		p("hex256", Theme::hex_to_color(b0_hex[i], true, "bg"));
	}
	for (int i = -10; i < 270; i += 7) {
		p("dec", Theme::dec_to_color(i, 255 - i, i / 2, false, "fg"));
		p("dec256", Theme::dec_to_color(i, 255 - i, i / 2, true, "bg"));
		p("grey256", Theme::dec_to_color(i, i, i, true, "fg"));
	}
	for (auto sc : { "celsius", "fahrenheit", "kelvin", "rankine", "x" }) {
		auto [v, u] = celsius_to(37, sc);
		printf("celsius %lld %s\n", v, u.c_str());
	}
}

static void themes() {
	for (const auto& name : Theme::themes) {
		auto slash = name.rfind('/');
		Config::set("color_theme", name);
		for (int lc = 0; lc < 2; lc++) for (int bg = 1; bg >= 0; bg--) {
			Config::set("lowcolor", (bool)lc);
			Config::set("theme_background", (bool)bg);
			Theme::setTheme();
			printf("theme %s %d %d\n", (slash == string::npos ? name : name.substr(slash + 1)).c_str(), lc, bg);
			p("reset", Fx::reset);
			bool tty = name == "TTY";
			for (int i = 0; b0_theme_names[i]; i++) {
				array<int, 3> d = tty ? array<int, 3>{0, 0, 0} : Theme::dec(b0_theme_names[i]);
				printf("c %s [%s] %d %d %d\n", b0_theme_names[i], Theme::c(b0_theme_names[i]).c_str(), d[0], d[1], d[2]);
			}
			for (int i = 0; b0_grads[i]; i++) {
				string g = b0_grads[i];
				if (tty and (g == "proc" or g == "proc_color")) continue;
				printf("g %s", g.c_str());
				for (const auto& e : Theme::g(g)) printf(" [%s]", e.c_str());
				printf("\n");
			}
		}
	}
	Config::set("color_theme", "Default"s);
	Config::set("lowcolor", false);
	Config::set("theme_background", true);
}

static void config(const char* sample) {
	vector<string> warn;
	const char* keys[] = { "update_ms", "truecolor", "color_theme", "proc_sorting", "nope", "presets", "shown_boxes", "log_level", 0 };
	const char* sv[][2] = {
		{ "log_level", "DEBUG" }, { "log_level", "LOUD" }, { "graph_symbol", "tty" }, { "graph_symbol", "x" },
		{ "graph_symbol_cpu", "default" }, { "graph_symbol_mem", "dots" }, { "shown_boxes", "" },
		{ "shown_boxes", "cpu proc" }, { "shown_boxes", "cpu gpu0" }, { "cpu_core_map", "4:0 5:1" },
		{ "cpu_core_map", "4:x" }, { "io_graph_speeds", "/mnt:100 /:20" }, { "io_graph_speeds", ":3" },
		{ "clock_format", "%H" }, { 0, 0 }
	};
	const char* iv[][2] = { { "update_ms", "99" }, { "update_ms", "100" }, { "update_ms", "86400001" },
		{ "update_ms", "abc" }, { "proc_tree_auto_collapse", "-1" }, { "proc_tree_auto_collapse", "10001" },
		{ "net_download", "12x" }, { "update_ms", "99999999999" }, { 0, 0 } };
	printf("== default config\n%s", Config::current_config().c_str());
	Config::load(sample, warn);
	for (auto& w : warn) printf("warning [%s]\n", w.c_str());
	printf("write_new %d\n", (int)Config::write_new);
	printf("== loaded config\n%s", Config::current_config().c_str());
	for (int i = 0; keys[i]; i++) p("as "s + keys[i], Config::getAsString(keys[i]));
	for (int i = 0; sv[i][0]; i++) {
		Config::validError = "";
		bool r = Config::stringValid(sv[i][0], sv[i][1]);
		printf("stringValid %s %s %d [%s]\n", sv[i][0], sv[i][1], (int)r, Config::validError.c_str());
	}
	for (int i = 0; iv[i][0]; i++) {
		Config::validError = "";
		bool r = Config::intValid(iv[i][0], iv[i][1]);
		printf("intValid %s %s %d [%s]\n", iv[i][0], iv[i][1], (int)r, Config::validError.c_str());
	}
	for (int i = 0; b0_presets[i]; i++) {
		Config::validError = "";
		bool r = Config::presetsValid(b0_presets[i]);
		printf("presets [%s] %d [%s]", b0_presets[i], (int)r, Config::validError.c_str());
		for (auto& s : Config::preset_list) printf(" <%s>", s.c_str());
		printf("\n");
	}
	Config::lock();
	Config::set("proc_tree", true);
	Config::flip("proc_tree");
	Config::flip("mem_graphs");
	Config::set("update_ms", 1500);
	Config::set("proc_sorting", "memory"s);
	printf("locked %d %d %d %s\n", (int)Config::getB("proc_tree"), (int)Config::getB("mem_graphs"), Config::getI("update_ms"), Config::getS("proc_sorting").c_str());
	Config::unlock();
	printf("unlocked %d %d %d %s\n", (int)Config::getB("proc_tree"), (int)Config::getB("mem_graphs"), Config::getI("update_ms"), Config::getS("proc_sorting").c_str());
	{ int r = Config::apply_preset("cpu:1:braille,proc:0:tty"); printf("apply %d", r); }
	for (auto& b : Config::current_boxes) printf(" %s", b.c_str());
	printf(" | %s %d %s %s\n", Config::getS("shown_boxes").c_str(), (int)Config::getB("cpu_bottom"), Config::getS("graph_symbol_cpu").c_str(), Config::getS("graph_symbol_proc").c_str());
	{ int r = Config::toggle_box("mem"); printf("toggle %d %s\n", r, Config::getS("shown_boxes").c_str()); }
	{ int r = Config::toggle_box("cpu"); printf("toggle %d %s\n", r, Config::getS("shown_boxes").c_str()); }
	printf("== final config\n%s", Config::current_config().c_str());
}

int main(int argc, char** argv) {
	if (argc < 3) { fprintf(stderr, "usage: b0_cxx THEMES_DIR SAMPLE.conf\n"); return 2; }
	setlocale(LC_ALL, "C.UTF-8");
	Term::width = 120;
	Term::height = 40;
	Theme::theme_dir = argv[1];
	tools();
	Theme::updateThemes();
	themes();
	config(argv[2]);
	return 0;
}
