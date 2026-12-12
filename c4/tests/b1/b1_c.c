/* b1_c.c -- B1's test, the C side: btop_draw and btop_shared as translated,
   fed a fixture's numbers frame by frame in place of a collector. b1_cxx.cpp
   does the same with upstream btop's C++. Usage: b1_c THEMES_DIR FIXTURE

   The fixture (fixtures/README.md) sets the config and the machine, then
   gives frames: each frame's numbers are pushed as a collector would, the
   processes go through Proc::collect's filter, sort and tree, and every
   shown box is drawn. Each frame's bytes are printed after a "=== frame"
   line. */
#include "../../src/btop.h"
#include <math.h>

int global_init_conf, global_resized, global_quitting;
char *global_overlay, *global_clock, *global_exit_error_msg;
int runner_stopping, runner_redraw, runner_pause_output, runner_active, runner_coreNum_reset;
int menu_active, menu_redraw;

static double uptime_s = 1000;
static u64 total_mem = 1;
static char *cpuhz;
double system_uptime(void) { return uptime_s; }
u64 mem_get_totalMem(void) { return total_mem; }
char *cpu_get_cpuHz(void) { return ts(cpuhz ? cpuhz : ""); }
void clean_quit(int sig) { exit(sig); }

static cpu_info cpu;
static mem_info mem;
static net_info net;
static VecProc procs;
static ProcCollect pc;

static void set_config(const char *key, const char *val) {
	if (cfg_isbool_key(key)) cfg_setB(key, stobool(val));
	else if (cfg_isint_key(key)) cfg_setI(key, atoi(val));
	else cfg_setS(key, val);
}

/* the rest of the line after n words */
static const char *rest(const char *line, int n) {
	while (n-- > 0) {
		while (*line == ' ') line++;
		while (*line && *line != ' ') line++;
	}
	while (*line == ' ') line++;
	return line;
}


/* the line's words, read one by one (not sscanf: C4IX's keeps 32 bits of a
   %lld, and the fixture's sizes are bigger) */
static const char *rp;
static void rd_start(const char *line, int skip) { rp = rest(line, skip); }
static i64 rd_ll(void) { char *e; i64 v; while (*rp == ' ') rp++; v = strtoll(rp, &e, 10); rp = e; return v; }
static u64 rd_u(void) { char *e; u64 v; while (*rp == ' ') rp++; v = strtoull(rp, &e, 10); rp = e; return v; }
static double rd_d(void) { char *e; double v; while (*rp == ' ') rp++; v = strtod(rp, &e); rp = e; return v; }
static void rd_w(char *b, int n) { int k = 0; while (*rp == ' ') rp++; while (*rp && *rp != ' ' && k < n - 1) b[k++] = *rp++; b[k] = 0; }
static void push_trim(VecLL *v, i64 x) { vpush(*v, x); vll_trim(v, 400); }

static proc_info *find_proc(i64 pid) {
	int i;
	for (i = 0; i < procs.n; i++) if (procs.a[i].pid == pid) return &procs.a[i];
	return 0;
}

static void details(i64 pid) {
	proc_info *p = find_proc(pid);
	int i;
	if (!p) return;
	if (pid != proc_detailed.last_pid) {
		detail_reset(&proc_detailed);
		proc_detailed.last_pid = pid;
	}
	proc_info_copy(&proc_detailed.entry, p);
	if (!cfg_getB("proc_per_core")) proc_detailed.entry.cpu_p *= shared_coreCount;
	push_trim(&proc_detailed.cpu_percent, clampll((i64)round(proc_detailed.entry.cpu_p), 0, 100));
	vll_trim(&proc_detailed.cpu_percent, proc_width);
	sset(&proc_detailed.elapsed, sec_to_dhms((u64)round(uptime_s) - proc_detailed.entry.cpu_s / (u64)shared_clk_tck, 0, 0));
	if ((int)strlen(proc_detailed.elapsed) > 8) proc_detailed.elapsed[strlen(proc_detailed.elapsed) - 3] = 0;
	if (!*proc_detailed.parent) {
		for (i = 0; i < procs.n; i++) if ((u64)procs.a[i].pid == proc_detailed.entry.ppid) { sset(&proc_detailed.parent, procs.a[i].name); break; }
	}
	sset(&proc_detailed.status, proc_state_name(proc_detailed.entry.state) ? proc_state_name(proc_detailed.entry.state) : "Unknown");
	push_trim(&proc_detailed.mem_bytes, (i64)proc_detailed.entry.mem);
	sset(&proc_detailed.memory, floating_humanizer(proc_detailed.entry.mem, 0, 0, 0, 0));
	if (proc_detailed.first_mem == -1 || proc_detailed.first_mem < vback(proc_detailed.mem_bytes) / 2 || proc_detailed.first_mem > vback(proc_detailed.mem_bytes) * 4) {
		u64 m = (u64)vback(proc_detailed.mem_bytes) * 2;
		proc_detailed.first_mem = (i64)(m < total_mem ? m : total_mem);
		proc_redraw = 1;
	}
	vll_trim(&proc_detailed.mem_bytes, proc_width);
}

int main(int argc, char **argv) {
	FILE *f;
	char line[4096];
	int frame = 0, i, in_frame = 0, no_update = 0, force = 0;
	VecLL found;
	int trace = getenv("B1_TRACE") != 0;
	if (argc < 3) { fprintf(stderr, "usage: b1_c THEMES_DIR FIXTURE\n"); return 2; }
	if (!(f = fopen(argv[2], "r"))) { perror(argv[2]); return 2; }
	sset(&theme_dir, argv[1]);
	memset(&found, 0, sizeof found);
	textedit_init(&proc_filter, "", 0);
	detail_reset(&proc_detailed);
	proc_detailed.last_pid = 0;
	sset(&global_clock, ""); sset(&global_overlay, "");
	cfg_setS("clock_format", "");
	while (fgets(line, sizeof line, f)) {
		char w[64];
		int k = (int)strlen(line);
		if (k && line[k - 1] == '\n') line[--k] = 0;
		if (!line[0] || line[0] == '#') continue;
		if (sscanf(line, "%63s", w) != 1) continue;
		if (seq(w, "config")) {
			char key[64];
			sscanf(line, "config %63s", key);
			set_config(key, rest(line, 2));
		}
		else if (seq(w, "size")) { rd_start(line, 1); term_height = (int)rd_ll(); term_width = (int)rd_ll(); }
		else if (seq(w, "cpu_name")) sset(&cpu_cpuName, rest(line, 1));
		else if (seq(w, "cpu_hz")) { sset(&cpuhz, rest(line, 1)); sset(&cpu_cpuHz, rest(line, 1)); }
		else if (seq(w, "cores")) {
			rd_start(line, 1); shared_coreCount = (long)rd_ll();
			for (i = 0; i < shared_coreCount; i++) { VecLL z; memset(&z, 0, sizeof z); vpush(cpu.core_percent, z); }
		}
		else if (seq(w, "fields")) {
			VecS fs = ssplit(rest(line, 1), ' ');
			for (i = 0; i < fs.n; i++) vpush(cpu_available_fields, xstrdup(fs.a[i]));
			vfree(fs);
		}
		else if (seq(w, "totalmem")) { rd_start(line, 1); total_mem = rd_u(); }
		else if (seq(w, "swap")) { rd_start(line, 1); mem_has_swap = (int)rd_ll(); }
		else if (seq(w, "iface")) sset(&net_selected_iface, rest(line, 1));
		else if (seq(w, "start")) {
			/* btop's main, once the config is read: boxes, themes, sizes, outlines */
			if (!cfg_set_boxes(cfg_getS("shown_boxes"))) { cfg_set_boxes("cpu mem net proc"); cfg_setS("shown_boxes", "cpu mem net proc"); }
			theme_updateThemes();
			theme_setTheme();
			draw_calcSizes();
			fputs("=== start\n", stdout); fputs(cpu_box, stdout); fputs(mem_box, stdout); fputs(net_box, stdout); fputs(proc_box, stdout); fputs("\n", stdout);
		}
		else if (seq(w, "frame")) {
			in_frame = 1;
			no_update = scontains(line, "no_update");
			force = scontains(line, "redraw");
			vclear(found);
			cfg_unlock();
			cfg_lock();
		}
		else if (seq(w, "set")) {
			char key[64];
			sscanf(line, "set %63s", key);
			set_config(key, rest(line, 2));
		}
		else if (seq(w, "resize")) {
			rd_start(line, 1); term_height = (int)rd_ll(); term_width = (int)rd_ll();
			global_resized = 1;
			draw_calcSizes();
			global_resized = 0;
		}
		else if (seq(w, "cpu")) {
			i64 v[CPU_NFIELDS];
			memset(v, 0, sizeof v);
			rd_start(line, 1); for (i = 0; i < CPU_NFIELDS; i++) v[i] = rd_ll();
			for (i = 0; i < CPU_NFIELDS; i++) push_trim(&cpu.cpu_percent[i], v[i]);
		}
		else if (seq(w, "core")) {
			VecS vs = ssplit(rest(line, 1), ' ');
			for (i = 0; i < vs.n && i < cpu.core_percent.n; i++) push_trim(&cpu.core_percent.a[i], atoll(vs.a[i]));
			vfree(vs);
		}
		else if (seq(w, "load")) { rd_start(line, 1); cpu.load_avg[0] = rd_d(); cpu.load_avg[1] = rd_d(); cpu.load_avg[2] = rd_d(); }
		else if (seq(w, "uptime")) { rd_start(line, 1); uptime_s = rd_d(); }
		else if (seq(w, "mem")) {
			u64 *s = mem.stats;
			rd_start(line, 1); for (i = 0; i < 7; i++) s[i] = rd_u();
		}
		else if (seq(w, "memp")) {
			i64 v[MEM_NSTATS];
			rd_start(line, 1); for (i = 0; i < MEM_NSTATS; i++) v[i] = rd_ll();
			for (i = 0; i < MEM_NSTATS; i++) push_trim(&mem.percent[i], v[i]);
		}
		else if (seq(w, "disk")) {
			char mount[256], name[256];
			i64 total, used, fre, ior, iow, ioa;
			int up, fp;
			disk_info *d;
			rd_start(line, 1); rd_w(mount, 256); rd_w(name, 256); total = rd_ll(); used = rd_ll(); fre = rd_ll(); up = (int)rd_ll(); fp = (int)rd_ll(); ior = rd_ll(); iow = rd_ll(); ioa = rd_ll();
			if (!(d = map_get(&mem.disks, mount))) {
				d = disk_new();
				map_set(&mem.disks, mount, d);
				vpush(mem.disks_order, xstrdup(mount));
			}
			sset(&d->name, name);
			d->total = total; d->used = used; d->free = fre; d->used_percent = up; d->free_percent = fp;
			push_trim(&d->io_read, ior); push_trim(&d->io_write, iow); push_trim(&d->io_activity, ioa);
		}
		else if (seq(w, "net")) {
			char ip[128];
			int conn;
			u64 v[8];
			rd_start(line, 1); rd_w(ip, 128); conn = (int)rd_ll(); for (i = 0; i < 8; i++) v[i] = rd_u();
			sset(&net.ipv4, seq(ip, "-") ? "" : ip);
			net.connected = conn;
			net.stat[0].speed = v[0]; net.stat[0].top = v[1]; net.stat[0].total = v[2];
			net.stat[1].speed = v[3]; net.stat[1].top = v[4]; net.stat[1].total = v[5];
			net_graph_max[0] = v[6]; net_graph_max[1] = v[7];
			push_trim(&net.bandwidth[0], (i64)v[0]);
			push_trim(&net.bandwidth[1], (i64)v[3]);
		}
		else if (seq(w, "proc")) {
			/* proc PID PPID STATE THREADS MEM CPU_P CPU_C NICE CPU_S USER NAME|CMD */
			i64 pid, ppid, threads, nice;
			u64 m, cpu_s;
			double cp, cc;
			char state[8], user[64];
			const char *nc = rest(line, 11), *bar = strchr(nc, '|');
			proc_info *p;
			rd_start(line, 1); pid = rd_ll(); ppid = rd_ll(); rd_w(state, 8); threads = rd_ll(); m = rd_u(); cp = rd_d(); cc = rd_d(); nice = rd_ll(); cpu_s = rd_u(); rd_w(user, 64);
			if (!(p = find_proc(pid))) {
				proc_info z;
				if (cfg_getB("pause_proc_list")) continue;
				proc_info_init(&z, pid);
				vpush(procs, z);
				p = &vback(procs);
				sset(&p->name, bar ? tsn(nc, (int)(bar - nc)) : nc);
				sset(&p->cmd, bar ? bar + 1 : "");
				sset(&p->user, user);
			}
			vpush(found, pid);
			p->ppid = (u64)ppid; p->state = state[0]; p->threads = threads; p->mem = m; p->cpu_p = cp; p->cpu_c = cc; p->p_nice = nice; p->cpu_s = cpu_s;
		}
		else if (seq(w, "key")) {
			/* the input B4 will route; here the selection keys */
			proc_selection(rest(line, 1));
		}
		else if (seq(w, "end") && in_frame) {
			Buf out;
			int pause = cfg_getB("pause_proc_list");
			memset(&out, 0, sizeof out);
			in_frame = 0;
			frame++;
			if (trace) { fprintf(stderr, "trace: frame %d end\n", frame); fflush(stderr); }
			/* the processes: what the collector keeps, then btop's filter, sort and tree */
			proc_collect_begin(&pc);
			if (!no_update || !procs.n) {
				pc.should_filter = 1;
				if (!pause) {
					int j = 0;
					for (i = 0; i < procs.n; i++) {
						int seen = 0, k;
						for (k = 0; k < found.n; k++) if (found.a[k] == procs.a[i].pid) { seen = 1; break; }
						if (seen) procs.a[j++] = procs.a[i];
						else proc_info_free(&procs.a[i]);
					}
					procs.n = j;
				}
				if (cfg_getB("show_detailed")) details(cfg_getI("detailed_pid"));
			}
			proc_collect_finish(&procs, &pc, no_update, &found);
			for (i = 0; i < cfg_current_boxes.n; i++) {
				const char *b = cfg_current_boxes.a[i];
				(void)b;
			}
			if (trace) { fputs("trace: procs done\n", stderr); fflush(stderr); }
			if (vs_contains(&cfg_current_boxes, "cpu")) b_add(&out, cpu_draw(&cpu, force, no_update));
			if (trace) { fputs("trace: cpu drawn\n", stderr); fflush(stderr); }
			if (vs_contains(&cfg_current_boxes, "mem")) b_add(&out, mem_draw(&mem, force, no_update));
			if (trace) { fputs("trace: mem drawn\n", stderr); fflush(stderr); }
			if (vs_contains(&cfg_current_boxes, "net")) b_add(&out, net_draw(&net, force, no_update));
			if (trace) { fputs("trace: net drawn\n", stderr); fflush(stderr); }
			if (vs_contains(&cfg_current_boxes, "proc")) b_add(&out, proc_draw(&procs, force, no_update));
			if (trace) { fputs("trace: proc drawn\n", stderr); fflush(stderr); }
			printf("=== frame %d\n", frame); fputs(b_str(&out), stdout); fputs("\n", stdout);
			b_free(&out);
			tmp_reset();
		}
	}
	fclose(f);
	return 0;
}
