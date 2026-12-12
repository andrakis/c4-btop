// b1_cxx.cpp -- B1's test, the reference side: upstream btop's own
// btop_draw.cpp and btop_shared.cpp (with tools, theme, config and log),
// fed the fixture's numbers as b1_c.c feeds the translation. The end of
// Proc::collect is copied from src/linux/btop_collect.cpp, whose collecting
// part the fixture stands in for. Usage: b1_cxx THEMES_DIR FIXTURE
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include "btop_config.hpp"
#include "btop_draw.hpp"
#include "btop_input.hpp"
#include "btop_menu.hpp"
#include "btop_shared.hpp"
#include "btop_theme.hpp"
#include "btop_tools.hpp"

using namespace std;
using namespace Tools;
namespace rng = std::ranges;

// ---- what btop's other units define ----
namespace Global {
	const string Version = "1.4.8";
	const vector<array<string, 2>> Banner_src = {
		{"#E62525", "██████╗ ████████╗ ██████╗ ██████╗"},
		{"#CD2121", "██╔══██╗╚══██╔══╝██╔═══██╗██╔══██╗   ██╗    ██╗"},
		{"#B31D1D", "██████╔╝   ██║   ██║   ██║██████╔╝ ██████╗██████╗"},
		{"#9A1919", "██╔══██╗   ██║   ██║   ██║██╔═══╝  ╚═██╔═╝╚═██╔═╝"},
		{"#801414", "██████╔╝   ██║   ╚██████╔╝██║        ╚═╝    ╚═╝"},
		{"#000000", "╚═════╝    ╚═╝    ╚═════╝ ╚═╝"},
	};
	atomic<bool> init_conf(false), resized(false), quitting(false);
	string exit_error_msg, overlay, clock;
	uid_t real_uid, set_uid;
}
namespace Runner {
	Tools::atomic_waiting_lock active;
	atomic<bool> stopping(false), redraw(false), coreNum_reset(false);
	bool pause_output = false;
}
namespace Input {
	std::unordered_map<string, Mouse_loc> mouse_mappings;
	atomic<bool> polling(false);
	void interrupt() {}
}
namespace Menu { atomic<bool> active(false); bool redraw = false; }
namespace Shared { long coreCount = 1, page_size = 4096, clk_tck = 100; }
namespace Cpu {
	bool got_sensors = false, cpu_temp_only = false, has_battery = false, supports_watts = false;
	string cpuName, cpuHz;
	vector<string> available_fields, available_sensors;
	tuple<int, float, long, string> current_bat = {-1, -1, -1, ""};
	static string hz;
	auto get_cpuHz() -> string { return hz; }
}
namespace Mem {
	bool has_swap = false;
	int disk_ios = 0;
	static uint64_t total = 1;
	uint64_t get_totalMem() { return total; }
}
namespace Net {
	string selected_iface;
	vector<string> interfaces;
	bool rescale = true;
	std::unordered_map<string, uint64_t> graph_max = {{"download", 0}, {"upload", 0}};
}
namespace Proc {
	atomic<int> numpids(0);
	atomic<int> detailed_pid(0);
	int collapse = -1, expand = -1, filter_found = 0, toggle_children = -1, collapse_all = -1;
	detail_container detailed;
}
namespace Tools {
	static double up = 1000;
	double system_uptime() { return up; }
}
void clean_quit(int sig) { exit(sig); }

// ---- the fixture's machine ----
static Cpu::cpu_info cpu;
static Mem::mem_info mem;
static Net::net_info net;
static vector<Proc::proc_info> current_procs;
static string current_filter, current_sort;
static bool current_rev = false, is_tree_mode = false;

static void set_config(const string& key, const string& val) {
	if (Config::bools.contains(key)) Config::set(Config::bools.find(key)->first, stobool(val));
	else if (Config::ints.contains(key)) Config::set(Config::ints.find(key)->first, stoi(val));
	else Config::set(Config::strings.find(key)->first, val);
}

static string rest(const string& line, int n) {
	size_t i = 0;
	while (n-- > 0) {
		while (i < line.size() and line[i] == ' ') i++;
		while (i < line.size() and line[i] != ' ') i++;
	}
	while (i < line.size() and line[i] == ' ') i++;
	return line.substr(i);
}

static void push_trim(deque<long long>& v, long long x) { v.push_back(x); while (v.size() > 400) v.pop_front(); }

static void details(size_t pid) {
	using namespace Proc;
	auto p_info = rng::find(current_procs, pid, &proc_info::pid);
	if (p_info == current_procs.end()) return;
	if (pid != detailed.last_pid) {
		detailed = {};
		detailed.last_pid = pid;
	}
	detailed.entry = *p_info;
	if (not Config::getB("proc_per_core")) detailed.entry.cpu_p *= Shared::coreCount;
	push_trim(detailed.cpu_percent, clamp((long long)round(detailed.entry.cpu_p), 0ll, 100ll));
	while (cmp_greater(detailed.cpu_percent.size(), width)) detailed.cpu_percent.pop_front();
	detailed.elapsed = sec_to_dhms((uint64_t)round(system_uptime()) - (detailed.entry.cpu_s / Shared::clk_tck));
	if (detailed.elapsed.size() > 8) detailed.elapsed.resize(detailed.elapsed.size() - 3);
	if (detailed.parent.empty()) {
		auto p_entry = rng::find(current_procs, detailed.entry.ppid, &proc_info::pid);
		if (p_entry != current_procs.end()) detailed.parent = p_entry->name;
	}
	detailed.status = (proc_states.contains(detailed.entry.state)) ? proc_states.at(detailed.entry.state) : "Unknown";
	push_trim(detailed.mem_bytes, detailed.entry.mem);
	detailed.memory = floating_humanizer(detailed.entry.mem);
	if (detailed.first_mem == -1 or detailed.first_mem < detailed.mem_bytes.back() / 2 or detailed.first_mem > detailed.mem_bytes.back() * 4) {
		detailed.first_mem = min((uint64_t)detailed.mem_bytes.back() * 2, Mem::get_totalMem());
		redraw = true;
	}
	while (cmp_greater(detailed.mem_bytes.size(), width)) detailed.mem_bytes.pop_front();
}

int main(int argc, char** argv) {
	if (argc < 3) { fprintf(stderr, "usage: b1_cxx THEMES_DIR FIXTURE\n"); return 2; }
	setlocale(LC_ALL, "C.UTF-8");
	ifstream f(argv[2]);
	Theme::theme_dir = argv[1];
	Config::set("clock_format", ""s);
	string line;
	int frame = 0;
	bool in_frame = false, no_update = false, force = false;
	vector<size_t> found;
	while (getline(f, line)) {
		if (line.empty() or line[0] == '#') continue;
		istringstream is(line);
		string w;
		is >> w;
		if (w == "config") { string key; is >> key; set_config(key, rest(line, 2)); }
		else if (w == "size") { int h, wd; is >> h >> wd; Term::height = h; Term::width = wd; }
		else if (w == "cpu_name") Cpu::cpuName = rest(line, 1);
		else if (w == "cpu_hz") { Cpu::hz = rest(line, 1); Cpu::cpuHz = rest(line, 1); }
		else if (w == "cores") { is >> Shared::coreCount; cpu.core_percent.resize(Shared::coreCount); }
		else if (w == "fields") { string x; while (is >> x) Cpu::available_fields.push_back(x); }
		else if (w == "totalmem") is >> Mem::total;
		else if (w == "swap") { int s; is >> s; Mem::has_swap = s; }
		else if (w == "iface") Net::selected_iface = rest(line, 1);
		else if (w == "start") {
			if (not Config::set_boxes(Config::getS("shown_boxes"))) { Config::set_boxes("cpu mem net proc"); Config::set("shown_boxes", "cpu mem net proc"s); }
			Theme::updateThemes();
			Theme::setTheme();
			Draw::calcSizes();
			printf("=== start\n%s%s%s%s\n", Cpu::box.c_str(), Mem::box.c_str(), Net::box.c_str(), Proc::box.c_str());
		}
		else if (w == "frame") {
			in_frame = true;
			no_update = line.find("no_update") != string::npos;
			force = line.find("redraw") != string::npos;
			found.clear();
			Config::unlock();
			Config::lock();
		}
		else if (w == "set") { string key; is >> key; set_config(key, rest(line, 2)); }
		else if (w == "resize") {
			int h, wd; is >> h >> wd; Term::height = h; Term::width = wd;
			Global::resized = true;
			Draw::calcSizes();
			Global::resized = false;
		}
		else if (w == "cpu") {
			static const char* names[] = { "total", "user", "nice", "system", "idle", "iowait", "irq", "softirq", "steal", "guest", "guest_nice" };
			for (auto n : names) { long long v = 0; is >> v; push_trim(cpu.cpu_percent.at(n), v); }
		}
		else if (w == "core") { for (size_t i = 0; i < cpu.core_percent.size(); i++) { long long v; if (not (is >> v)) break; push_trim(cpu.core_percent[i], v); } }
		else if (w == "load") is >> cpu.load_avg[0] >> cpu.load_avg[1] >> cpu.load_avg[2];
		else if (w == "uptime") is >> Tools::up;
		else if (w == "mem") { for (auto n : {"used", "available", "cached", "free", "swap_total", "swap_used", "swap_free"}) is >> mem.stats.at(n); }
		else if (w == "memp") { for (auto n : {"used", "available", "cached", "free", "swap_total", "swap_used", "swap_free"}) { long long v; is >> v; push_trim(mem.percent.at(n), v); } }
		else if (w == "disk") {
			string mount, name; long long total, used, fre, ior, iow, ioa; int up, fp;
			is >> mount >> name >> total >> used >> fre >> up >> fp >> ior >> iow >> ioa;
			if (not mem.disks.contains(mount)) { mem.disks[mount] = {}; mem.disks_order.push_back(mount); }
			auto& d = mem.disks.at(mount);
			d.name = name; d.total = total; d.used = used; d.free = fre; d.used_percent = up; d.free_percent = fp;
			push_trim(d.io_read, ior); push_trim(d.io_write, iow); push_trim(d.io_activity, ioa);
		}
		else if (w == "net") {
			string ip; int conn; uint64_t v[8];
			is >> ip >> conn; for (auto& x : v) is >> x;
			net.ipv4 = ip == "-" ? "" : ip;
			net.connected = conn;
			auto& d = net.stat.at("download"); auto& u = net.stat.at("upload");
			d.speed = v[0]; d.top = v[1]; d.total = v[2]; u.speed = v[3]; u.top = v[4]; u.total = v[5];
			Net::graph_max["download"] = v[6]; Net::graph_max["upload"] = v[7];
			push_trim(net.bandwidth.at("download"), v[0]);
			push_trim(net.bandwidth.at("upload"), v[3]);
		}
		else if (w == "proc") {
			size_t pid; long long ppid, threads, nice; uint64_t m, cpu_s; double cp, cc; string state, user;
			is >> pid >> ppid >> state >> threads >> m >> cp >> cc >> nice >> cpu_s >> user;
			string nc = rest(line, 11);
			auto bar = nc.find('|');
			auto it = rng::find(current_procs, pid, &Proc::proc_info::pid);
			if (it == current_procs.end()) {
				if (Config::getB("pause_proc_list")) continue;
				current_procs.push_back({pid});
				it = current_procs.end() - 1;
				it->name = bar == string::npos ? nc : nc.substr(0, bar);
				it->cmd = bar == string::npos ? "" : nc.substr(bar + 1);
				it->user = user;
			}
			found.push_back(pid);
			it->ppid = ppid; it->state = state[0]; it->threads = threads; it->mem = m; it->cpu_p = cp; it->cpu_c = cc; it->p_nice = nice; it->cpu_s = cpu_s;
		}
		else if (w == "key") Proc::selection(rest(line, 1));
		else if (w == "end" and in_frame) {
			using namespace Proc;
			in_frame = false;
			frame++;
			const auto& sorting = Config::getS("proc_sorting");
			auto reverse = Config::getB("proc_reversed");
			const auto& filter = Config::getS("proc_filter");
			auto tree = Config::getB("proc_tree");
			const auto pause_proc_list = Config::getB("pause_proc_list");
			bool should_filter = current_filter != filter;
			if (should_filter) current_filter = filter;
			bool sorted_change = (sorting != current_sort or reverse != current_rev or should_filter);
			bool tree_mode_change = tree != is_tree_mode;
			if (sorted_change) { current_sort = sorting; current_rev = reverse; }
			if (tree_mode_change) is_tree_mode = tree;
			if (not no_update or current_procs.empty()) {
				should_filter = true;
				if (not pause_proc_list) {
					auto eraser = rng::remove_if(current_procs, [&](const auto& element){ return not v_contains(found, element.pid); });
					current_procs.erase(eraser.begin(), eraser.end());
				}
				if (Config::getB("show_detailed")) details(Config::getI("detailed_pid"));
			}
			// ---- from here, src/linux/btop_collect.cpp's Proc::collect ----
			if (should_filter) {
				filter_found = 0;
				for (auto& p : current_procs) {
					if (not tree and not filter.empty()) {
						if (!matches_filter(p, filter)) { p.filtered = true; filter_found++; }
						else p.filtered = false;
					}
					else p.filtered = false;
				}
			}
			if ((sorted_change or tree_mode_change) or (not no_update and not pause_proc_list))
				proc_sorter(current_procs, sorting, reverse, tree);
			if (tree and (not no_update or should_filter or sorted_change)) {
				bool locate_selection = false;
				if (toggle_children != -1) {
					auto collapser = rng::find(current_procs, toggle_children, &proc_info::pid);
					if (collapser != current_procs.end()) {
						for (auto& p : current_procs) {
							if (p.ppid == collapser->pid) {
								auto child = rng::find(current_procs, p.pid, &proc_info::pid);
								if (child != current_procs.end()) child->collapsed = not child->collapsed;
							}
						}
						if (Config::ints.at("proc_selected") > 0) locate_selection = true;
					}
					toggle_children = -1;
				}
				if (auto find_pid = (collapse != -1 ? collapse : expand); find_pid != -1) {
					auto collapser = rng::find(current_procs, find_pid, &proc_info::pid);
					if (collapser != current_procs.end()) {
						if (collapse == expand) collapser->collapsed = not collapser->collapsed;
						else if (collapse > -1) collapser->collapsed = true;
						else if (expand > -1) collapser->collapsed = false;
						if (Config::ints.at("proc_selected") > 0) locate_selection = true;
					}
					collapse = expand = -1;
				}
				if (collapse_all != -1) {
					toggle_tree_collapse(current_procs);
					collapse_all = -1;
					if (Config::ints.at("proc_selected") > 0) locate_selection = true;
				}
				if (should_filter or not filter.empty()) filter_found = 0;
				vector<tree_proc> tree_procs;
				tree_procs.reserve(current_procs.size());
				if (!pause_proc_list) {
					for (auto& p : current_procs) {
						if (not v_contains(found, p.ppid)) p.ppid = 0;
					}
				}
				rng::stable_sort(current_procs, rng::less{}, & proc_info::ppid);
				_auto_collapse_oversized(current_procs, tree_mode_change);
				for (auto& p : rng::equal_range(current_procs, current_procs.at(0).ppid, rng::less{}, &proc_info::ppid)) {
					_tree_gen(p, current_procs, tree_procs, 0, false, filter, false, no_update, should_filter);
				}
				int index = 0;
				tree_sort(tree_procs, sorting, reverse, (pause_proc_list and not (sorted_change or tree_mode_change)), index, current_procs.size());
				for (auto t = tree_procs.begin(); t != tree_procs.end(); ++t) {
					_collect_prefixes(*t, t == tree_procs.end() - 1);
				}
				rng::stable_sort(current_procs, rng::less {}, &proc_info::tree_index);
				if (locate_selection) {
					int loc = rng::find(current_procs, Proc::selected_pid, &proc_info::pid)->tree_index;
					if (Config::ints.at("proc_start") >= loc or Config::ints.at("proc_start") <= loc - Proc::select_max)
						Config::ints.at("proc_start") = max(0, loc - 1);
					Config::ints.at("proc_selected") = loc - Config::ints.at("proc_start") + 1;
				}
			}
			numpids = (int)current_procs.size() - filter_found;
			// ---- the runner: each box shown, in btop's order ----
			string out;
			if (v_contains(Config::current_boxes, "cpu"s)) out += Cpu::draw(cpu, force, no_update);
			if (v_contains(Config::current_boxes, "mem"s)) out += Mem::draw(mem, force, no_update);
			if (v_contains(Config::current_boxes, "net"s)) out += Net::draw(net, force, no_update);
			if (v_contains(Config::current_boxes, "proc"s)) out += Proc::draw(current_procs, force, no_update);
			out.erase(std::remove(out.begin(), out.end(), '\0'), out.end());
			printf("=== frame %d\n%s\n", frame, out.c_str());
		}
	}
	return 0;
}
