/* btop_shared.c -- btop's src/btop_shared.cpp in C, and what every btop
   collector defines alike: the boxes' collector-side state, and the end of
   Proc::collect (filter, sort, tree), which each of btop's collectors has
   word for word.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0 */
#include "btop.h"
#include <regex.h>

/* ---- state btop's collectors define ---- */
long shared_coreCount = 1, shared_page_size = 4096, shared_clk_tck = 100;
char *cpu_cpuName, *cpu_cpuHz, *cpu_container_engine;
int cpu_got_sensors, cpu_cpu_temp_only, cpu_has_battery, cpu_supports_watts;
VecS cpu_available_fields, cpu_available_sensors;
int cpu_bat_percent = -1; float cpu_bat_watts = -1; long cpu_bat_seconds = -1; char *cpu_bat_status;
int mem_has_swap, mem_disk_ios;
char *net_selected_iface;
VecS net_interfaces;
int net_rescale = 1;
u64 net_graph_max[2];
int proc_numpids, proc_detailed_pid;
int proc_collapse = -1, proc_expand = -1, proc_filter_found, proc_toggle_children = -1, proc_collapse_all = -1;
detail_container proc_detailed;

const char *cpu_field_names[CPU_NFIELDS] = {
	"total", "user", "nice", "system", "idle", "iowait", "irq", "softirq", "steal", "guest", "guest_nice"
};

VecLL *cpu_percent_of(cpu_info *c, const char *field) {
	static VecLL empty;
	int i;
	for (i = 0; i < CPU_NFIELDS; i++) if (seq(cpu_field_names[i], field)) return &c->cpu_percent[i];
	logger_error("safeVal() called with invalid key: [%s] (Compile btop with DEBUG=true for more extensive logging!)", field);
	empty.n = 0;
	return &empty;
}

const char *proc_sort_vector[] = { "pid", "name", "command", "threads", "user", "memory", "cpu direct", "cpu lazy", 0 };

const char *proc_state_name(int state) {
	switch (state) {
	case 'R': return "Running";
	case 'S': return "Sleeping";
	case 'D': return "Waiting";
	case 'Z': return "Zombie";
	case 'T': return "Stopped";
	case 't': return "Tracing";
	case 'X': return "Dead";
	case 'x': return "Dead";
	case 'K': return "Wakekill";
	case 'W': return "Unknown";
	case 'P': return "Parked";
	}
	return 0;
}

void proc_info_init(proc_info *p, i64 pid) {
	memset(p, 0, sizeof *p);
	p->pid = pid;
	p->state = '0';
	p->name = xstrdup(""); p->cmd = xstrdup(""); p->short_cmd = xstrdup(""); p->user = xstrdup(""); p->prefix = xstrdup("");
}

void proc_info_free(proc_info *p) {
	free(p->name); free(p->cmd); free(p->short_cmd); free(p->user); free(p->prefix);
	memset(p, 0, sizeof *p);
}

void proc_info_copy(proc_info *dst, const proc_info *src) {
	proc_info_free(dst);
	*dst = *src;
	dst->name = xstrdup(src->name ? src->name : "");
	dst->cmd = xstrdup(src->cmd ? src->cmd : "");
	dst->short_cmd = xstrdup(src->short_cmd ? src->short_cmd : "");
	dst->user = xstrdup(src->user ? src->user : "");
	dst->prefix = xstrdup(src->prefix ? src->prefix : "");
}

void detail_reset(detail_container *d) {
	proc_info_free(&d->entry);
	free(d->elapsed); free(d->parent); free(d->status); free(d->io_read); free(d->io_write); free(d->memory);
	vfree(d->cpu_percent);
	vfree(d->mem_bytes);
	memset(d, 0, sizeof *d);
	proc_info_init(&d->entry, 0);
	d->first_mem = -1;
	d->elapsed = xstrdup(""); d->parent = xstrdup(""); d->status = xstrdup(""); d->io_read = xstrdup("");
	d->io_write = xstrdup(""); d->memory = xstrdup("");
}

/* ---- Cpu::trim_name ---- */
char *cpu_trim_name(const char *name_in) {
	VecS name_vec = ssplit(name_in, ' ');
	char *name = ts(name_in);
	int i;
	if ((scontains(name, "Xeon") || vs_contains(&name_vec, "Duo")) && vs_contains(&name_vec, "CPU")) {
		int cpu_pos = vs_index(&name_vec, "CPU");
		if (cpu_pos < name_vec.n - 1 && !sends(name_vec.a[cpu_pos + 1], ")")) name = name_vec.a[cpu_pos + 1];
		else name = ts("");
	}
	else if (vs_contains(&name_vec, "Ryzen")) {
		int ryz_pos = vs_index(&name_vec, "Ryzen"), tokens = 0;
		name = ts("Ryzen");
		for (i = ryz_pos + 1; i < name_vec.n && tokens < 2; i++) {
			const char *p = name_vec.a[i];
			if (!seq(p, "AI") && !seq(p, "PRO") && !seq(p, "H") && !seq(p, "HX")) tokens++;
			name = tcat(name, " ", p, (char *)0);
		}
	}
	else if (scontains(name, "Intel") && vs_contains(&name_vec, "CPU")) {
		int cpu_pos = vs_index(&name_vec, "CPU");
		if (cpu_pos < name_vec.n - 1 && !sends(name_vec.a[cpu_pos + 1], ")") && !seq(name_vec.a[cpu_pos + 1], "@"))
			name = name_vec.a[cpu_pos + 1];
		else name = ts("");
	}
	else name = ts("");

	if (!*name && name_vec.n) {
		static const char *rm[] = { "Processor", "CPU", "(R)", "(TM)", "Intel", "AMD", "Apple", "Core", 0 };
		Buf b;
		memset(&b, 0, sizeof b);
		for (i = 0; i < name_vec.n; i++) {
			if (seq(name_vec.a[i], "@")) break;
			b_cat(&b, name_vec.a[i], " ", (char *)0);
		}
		if (b.n) b.p[--b.n] = 0;
		name = b_tmp(&b);
		b_free(&b);
		for (i = 0; rm[i]; i++) {
			name = s_replace(name, rm[i], "");
			name = s_replace(name, "  ", " ");
		}
		name = trim(name, " ");
	}
	vfree(name_vec);
	return name;
}

/* ---- a stable sort (merge sort), as std::ranges::stable_sort ---- */
void stable_sort_(void *base, int n, int size, int (*cmp)(const void *, const void *)) {
	char *a = base, *tmp_;
	int width, i;
	if (n < 2) return;
	tmp_ = xmalloc(n * size);
	for (width = 1; width < n; width *= 2) {
		for (i = 0; i < n; i += 2 * width) {
			int lo = i, mid = mini(i + width, n), hi = mini(i + 2 * width, n), l = lo, r = mid, k = lo;
			while (l < mid && r < hi) {
				if (cmp(a + r * size, a + l * size) < 0) { memcpy(tmp_ + k * size, a + r * size, (size_t)size); r++; }
				else { memcpy(tmp_ + k * size, a + l * size, (size_t)size); l++; }
				k++;
			}
			while (l < mid) { memcpy(tmp_ + k * size, a + l * size, (size_t)size); l++; k++; }
			while (r < hi) { memcpy(tmp_ + k * size, a + r * size, (size_t)size); r++; k++; }
		}
		memcpy(a, tmp_, (size_t)n * size);
	}
	free(tmp_);
}

/* comparators: <0 when a must come before b */
#define CMPV(x, y) ((x) < (y) ? -1 : (x) > (y) ? 1 : 0)
static int c_pid_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->pid, ((const proc_info *)b)->pid); }
static int c_pid_desc(const void *a, const void *b) { return -c_pid_asc(a, b); }
static int c_name_asc(const void *a, const void *b) { return strcmp(((const proc_info *)a)->name, ((const proc_info *)b)->name); }
static int c_name_desc(const void *a, const void *b) { return -c_name_asc(a, b); }
static int c_cmd_asc(const void *a, const void *b) { return strcmp(((const proc_info *)a)->cmd, ((const proc_info *)b)->cmd); }
static int c_cmd_desc(const void *a, const void *b) { return -c_cmd_asc(a, b); }
static int c_thr_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->threads, ((const proc_info *)b)->threads); }
static int c_thr_desc(const void *a, const void *b) { return -c_thr_asc(a, b); }
static int c_user_asc(const void *a, const void *b) { return strcmp(((const proc_info *)a)->user, ((const proc_info *)b)->user); }
static int c_user_desc(const void *a, const void *b) { return -c_user_asc(a, b); }
static int c_mem_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->mem, ((const proc_info *)b)->mem); }
static int c_mem_desc(const void *a, const void *b) { return -c_mem_asc(a, b); }
static int c_cpup_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->cpu_p, ((const proc_info *)b)->cpu_p); }
static int c_cpup_desc(const void *a, const void *b) { return -c_cpup_asc(a, b); }
static int c_cpuc_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->cpu_c, ((const proc_info *)b)->cpu_c); }
static int c_cpuc_desc(const void *a, const void *b) { return -c_cpuc_asc(a, b); }
static int c_ppid_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->ppid, ((const proc_info *)b)->ppid); }
static int c_tidx_asc(const void *a, const void *b) { return CMPV(((const proc_info *)a)->tree_index, ((const proc_info *)b)->tree_index); }

static int sort_index(const char *sorting) {
	int i;
	for (i = 0; proc_sort_vector[i]; i++) if (seq(proc_sort_vector[i], sorting)) return i;
	return i;
}

void proc_sorter(VecProc *v, const char *sorting, int reverse, int tree) {
	static int (*const rev[8])(const void *, const void *) = { c_pid_asc, c_name_desc, c_cmd_desc, c_thr_asc, c_user_desc, c_mem_asc, c_cpup_asc, c_cpuc_asc };
	static int (*const fwd[8])(const void *, const void *) = { c_pid_desc, c_name_asc, c_cmd_asc, c_thr_desc, c_user_asc, c_mem_desc, c_cpup_desc, c_cpuc_desc };
	int k = sort_index(sorting);
	if (k < 8) stable_sort_(v->a, v->n, (int)sizeof(proc_info), reverse ? rev[k] : fwd[k]);
	/* "cpu lazy": processes over a threshold to the front, whatever their total */
	if (!tree && !reverse && seq(sorting, "cpu lazy")) {
		double max = 10.0, target = 30.0;
		int i, x = 0, offset = 0;
		for (i = 0; i < v->n; i++) {
			if (i <= 5 && v->a[i].cpu_p > max) max = v->a[i].cpu_p;
			else if (i == 6) target = max > 30.0 ? max : 10.0;
			if (i == offset && v->a[i].cpu_p > 30.0) offset++;
			else if (v->a[i].cpu_p > target) {
				proc_info t = v->a[i];
				memmove(v->a + offset + 1, v->a + offset, (size_t)(i - offset) * sizeof(proc_info));
				v->a[offset] = t;
				if (++x > 10) break;
			}
		}
	}
}

static int t_thr_asc(const void *a, const void *b) { return CMPV(((const tree_proc *)a)->entry->threads, ((const tree_proc *)b)->entry->threads); }
static int t_thr_desc(const void *a, const void *b) { return -t_thr_asc(a, b); }
static int t_mem_asc(const void *a, const void *b) { return CMPV(((const tree_proc *)a)->entry->mem, ((const tree_proc *)b)->entry->mem); }
static int t_mem_desc(const void *a, const void *b) { return -t_mem_asc(a, b); }
static int t_cpup_asc(const void *a, const void *b) { return CMPV(((const tree_proc *)a)->entry->cpu_p, ((const tree_proc *)b)->entry->cpu_p); }
static int t_cpup_desc(const void *a, const void *b) { return -t_cpup_asc(a, b); }
static int t_cpuc_asc(const void *a, const void *b) { return CMPV(((const tree_proc *)a)->entry->cpu_c, ((const tree_proc *)b)->entry->cpu_c); }
static int t_cpuc_desc(const void *a, const void *b) { return -t_cpuc_asc(a, b); }

/* As btop: its recursive call passes (collapsed or ...) as index_max, and
   collapsed takes its default, false. */
void proc_tree_sort(VecTree *v, const char *sorting, int reverse, int paused, int *c_index, int index_max, int collapsed) {
	int i;
	if (v->n > 1 && !paused) {
		int k = sort_index(sorting);
		int (*c)(const void *, const void *) = 0;
		if (reverse) c = k == 3 ? t_thr_asc : k == 5 ? t_mem_asc : k == 6 ? t_cpup_asc : k == 7 ? t_cpuc_asc : 0;
		else c = k == 3 ? t_thr_desc : k == 5 ? t_mem_desc : k == 6 ? t_cpup_desc : k == 7 ? t_cpuc_desc : 0;
		if (c) stable_sort_(v->a, v->n, (int)sizeof(tree_proc), c);
	}
	for (i = 0; i < v->n; i++) {
		tree_proc *r = &v->a[i];
		r->entry->tree_index = (collapsed || r->entry->filtered) ? index_max : (*c_index)++;
		if (r->children.n)
			proc_tree_sort((VecTree *)&r->children, sorting, reverse, paused, c_index,
				(collapsed || r->entry->collapsed || r->entry->tree_index == (i64)index_max), 0);
	}
}

static int re_search(regex_t *re, const char *s) { return regexec(re, s, 0, 0, 0) == 0; }
static int re_match(regex_t *re, const char *s) {
	regmatch_t m;
	return regexec(re, s, 1, &m, 0) == 0 && m.rm_so == 0 && m.rm_eo == (int)strlen(s);
}

int proc_matches_filter(const proc_info *p, const char *filter) {
	char *pid = titoa(p->pid);
	if (filter[0] == '!') {
		regex_t re;
		int r;
		if (!filter[1]) return 1;
		if (regcomp(&re, filter + 1, REG_EXTENDED) != 0) return 0;
		r = re_search(&re, pid) || re_search(&re, p->name) || re_match(&re, p->cmd) || re_search(&re, p->user);
		regfree(&re);
		return r;
	}
	return scontains(pid, filter) || s_contains_ic(p->name, filter) || s_contains_ic(p->cmd, filter) || s_contains_ic(p->user, filter);
}

void proc_tree_gen(proc_info *cur, VecProc *in, VecTree *out, int cur_depth, int collapsed,
	const char *filter, int found, int no_update, int should_filter) {
	int filtering = 0, i, lo, hi;
	tree_proc node;
	VecTree *children;
	if (!found && (should_filter || *filter)) {
		if (!proc_matches_filter(cur, filter)) {
			filtering = 1;
			cur->filtered = 1;
			proc_filter_found++;
		}
		else {
			found = 1;
			cur_depth = 0;
		}
	}
	else if (cur->filtered) cur->filtered = 0;
	cur->depth = cur_depth;

	memset(&node, 0, sizeof node);
	node.entry = cur;
	vpush(*out, node);
	if (!collapsed && !filtering) {
		cur->tree_index = out->n - 1;
		if (!*cur->short_cmd && *cur->cmd) {
			int sp = sfindc(cur->cmd, ' ');
			char *cmd_view = sp >= 0 ? tsn(cur->cmd, sp) : ts(cur->cmd);
			int sl = srfindc(cmd_view, '/');
			sset(&cur->short_cmd, cmd_view + (sl >= 0 ? sl + 1 : 0));
		}
	}
	else cur->tree_index = in->n;

	/* equal_range of in (sorted by ppid) for cur's pid */
	lo = 0; hi = in->n;
	while (lo < hi) { int mid = (lo + hi) / 2; if ((i64)in->a[mid].ppid < cur->pid) lo = mid + 1; else hi = mid; }
	for (i = lo; i < in->n && (i64)in->a[i].ppid == cur->pid; i++) {
		proc_info *p = &in->a[i];
		if (collapsed && !filtering) cur->filtered = 1;
		children = (VecTree *)&vback(*out).children;
		proc_tree_gen(p, in, children, cur_depth + 1, collapsed || cur->collapsed, filter, found, no_update, should_filter);
		if (!no_update && !filtering && (collapsed || cur->collapsed)) {
			if (p->state != 'X') {
				cur->cpu_p += p->cpu_p;
				cur->cpu_c += p->cpu_c;
				cur->mem += p->mem;
				cur->threads += p->threads;
			}
			proc_filter_found++;
			p->filtered = 1;
		}
		else if (!no_update && cfg_getB("proc_aggregate") && p->state != 'X') {
			cur->cpu_p += p->cpu_p;
			cur->cpu_c += p->cpu_c;
			cur->mem += p->mem;
			cur->threads += p->threads;
		}
	}
}

void proc_collect_prefixes(tree_proc *t, int is_last, const char *header) {
	const int is_filtered = t->entry->filtered;
	int i;
	if (is_filtered) t->entry->depth = 0;
	if (t->children.n) sset(&t->entry->prefix, tcat(header, t->entry->collapsed ? "[+]\xe2\x94\x80" : "[-]\xe2\x94\x80", (char *)0));
	else sset(&t->entry->prefix, tcat(header, is_last ? " \xe2\x94\x94\xe2\x94\x80" : " \xe2\x94\x9c\xe2\x94\x80", (char *)0));
	for (i = 0; i < t->children.n; i++)
		proc_collect_prefixes(&t->children.a[i], i == t->children.n - 1,
			is_filtered ? "" : tcat(header, is_last ? "   " : " \xe2\x94\x82 ", (char *)0));
}

void tree_free(VecTree *v) {
	int i;
	for (i = 0; i < v->n; i++) tree_free((VecTree *)&v->a[i].children);
	vfree(*v);
}

static int has_pid(VecProc *v, i64 pid) {
	int i;
	for (i = 0; i < v->n; i++) if (v->a[i].pid == pid) return 1;
	return 0;
}

static int is_parent(VecProc *v, i64 pid) {
	int i;
	for (i = 0; i < v->n; i++) if ((i64)v->a[i].ppid == pid) return 1;
	return 0;
}

void proc_toggle_tree_collapse(VecProc *v) {
	int i, do_collapse = 0;
	for (i = 0; i < v->n && !do_collapse; i++) {
		proc_info *p = &v->a[i];
		if (is_parent(v, p->pid) && has_pid(v, (i64)p->ppid) && !p->collapsed) do_collapse = 1;
	}
	for (i = 0; i < v->n; i++) {
		if (!has_pid(v, (i64)v->a[i].ppid)) continue;
		v->a[i].collapsed = do_collapse;
	}
}

void proc_auto_collapse_oversized(VecProc *v, int tree_mode_change) {
	const int threshold = cfg_getI("proc_tree_auto_collapse");
	u64 root_ppid;
	VecLL root_pids;
	int i, j;
	if (threshold <= 0 || !tree_mode_change || !v->n) return;
	root_ppid = v->a[0].ppid;
	memset(&root_pids, 0, sizeof root_pids);
	for (i = 0; i < v->n; i++) if (v->a[i].ppid == root_ppid) vpush(root_pids, v->a[i].pid);
	for (i = 0; i < v->n; i++) {
		proc_info *p = &v->a[i];
		int in_roots = 0, count = 0;
		for (j = 0; j < root_pids.n; j++) if (root_pids.a[j] == (i64)p->ppid) { in_roots = 1; break; }
		if (p->ppid == root_ppid || in_roots) continue;
		for (j = 0; j < v->n; j++) if ((i64)v->a[j].ppid == p->pid) count++;
		if (count >= threshold) p->collapsed = 1;
	}
	vfree(root_pids);
}

/* ---- Proc::collect's start and end, alike in every btop collector ---- */
static char *current_filter, *current_sort;
static int current_rev, is_tree_mode;

void proc_collect_begin(ProcCollect *pc) {
	const char *sorting = cfg_getS("proc_sorting"), *filter = cfg_getS("proc_filter");
	int reverse = cfg_getB("proc_reversed"), tree = cfg_getB("proc_tree");
	if (!current_filter) current_filter = xstrdup("");
	if (!current_sort) current_sort = xstrdup("");
	pc->should_filter = !seq(current_filter, filter);
	if (pc->should_filter) sset(&current_filter, filter);
	pc->sorted_change = !seq(sorting, current_sort) || reverse != current_rev || pc->should_filter;
	pc->tree_mode_change = tree != is_tree_mode;
	if (pc->sorted_change) {
		sset(&current_sort, sorting);
		current_rev = reverse;
	}
	if (pc->tree_mode_change) is_tree_mode = tree;
}

static int found_has(VecLL *found, i64 pid) {
	int i;
	for (i = 0; i < found->n; i++) if (found->a[i] == pid) return 1;
	return 0;
}

static proc_info *find_pid(VecProc *v, i64 pid) {
	int i;
	for (i = 0; i < v->n; i++) if (v->a[i].pid == pid) return &v->a[i];
	return 0;
}

void proc_collect_finish(VecProc *current_procs, ProcCollect *pc, int no_update, VecLL *found) {
	const char *sorting = cfg_getS("proc_sorting"), *filter = cfg_getS("proc_filter");
	int reverse = cfg_getB("proc_reversed"), tree = cfg_getB("proc_tree"), pause_proc_list = cfg_getB("pause_proc_list");
	int i;
	if (pc->should_filter) {
		proc_filter_found = 0;
		for (i = 0; i < current_procs->n; i++) {
			proc_info *p = &current_procs->a[i];
			if (!tree && *filter) {
				if (!proc_matches_filter(p, filter)) { p->filtered = 1; proc_filter_found++; }
				else p->filtered = 0;
			}
			else p->filtered = 0;
		}
	}
	if ((pc->sorted_change || pc->tree_mode_change) || (!no_update && !pause_proc_list))
		proc_sorter(current_procs, sorting, reverse, tree);

	if (tree && (!no_update || pc->should_filter || pc->sorted_change)) {
		int locate_selection = 0, find_pid_ = proc_collapse != -1 ? proc_collapse : proc_expand, index = 0, lo, hi;
		VecTree tree_procs;
		if (proc_toggle_children != -1) {
			proc_info *collapser = find_pid(current_procs, proc_toggle_children);
			if (collapser) {
				for (i = 0; i < current_procs->n; i++) {
					if (current_procs->a[i].ppid == (u64)collapser->pid) {
						proc_info *child = find_pid(current_procs, current_procs->a[i].pid);
						if (child) child->collapsed = !child->collapsed;
					}
				}
				if (cfg_getI("proc_selected") > 0) locate_selection = 1;
			}
			proc_toggle_children = -1;
		}
		if (find_pid_ != -1) {
			proc_info *collapser = find_pid(current_procs, find_pid_);
			if (collapser) {
				if (proc_collapse == proc_expand) collapser->collapsed = !collapser->collapsed;
				else if (proc_collapse > -1) collapser->collapsed = 1;
				else if (proc_expand > -1) collapser->collapsed = 0;
				if (cfg_getI("proc_selected") > 0) locate_selection = 1;
			}
			proc_collapse = proc_expand = -1;
		}
		if (proc_collapse_all != -1) {
			proc_toggle_tree_collapse(current_procs);
			proc_collapse_all = -1;
			if (cfg_getI("proc_selected") > 0) locate_selection = 1;
		}
		if (pc->should_filter || *filter) proc_filter_found = 0;
		memset(&tree_procs, 0, sizeof tree_procs);
		if (!pause_proc_list && found) {
			for (i = 0; i < current_procs->n; i++)
				if (!found_has(found, (i64)current_procs->a[i].ppid)) current_procs->a[i].ppid = 0;
		}
		stable_sort_(current_procs->a, current_procs->n, (int)sizeof(proc_info), c_ppid_asc);
		proc_auto_collapse_oversized(current_procs, pc->tree_mode_change);
		if (current_procs->n) {
			u64 root = current_procs->a[0].ppid;
			lo = 0;
			hi = 0;
			while (hi < current_procs->n && current_procs->a[hi].ppid == root) hi++;
			for (i = lo; i < hi; i++)
				proc_tree_gen(&current_procs->a[i], current_procs, &tree_procs, 0, 0, filter, 0, no_update, pc->should_filter);
		}
		proc_tree_sort(&tree_procs, sorting, reverse, pause_proc_list && !(pc->sorted_change || pc->tree_mode_change), &index, current_procs->n, 0);
		for (i = 0; i < tree_procs.n; i++) proc_collect_prefixes(&tree_procs.a[i], i == tree_procs.n - 1, "");
		tree_free(&tree_procs);
		stable_sort_(current_procs->a, current_procs->n, (int)sizeof(proc_info), c_tidx_asc);
		if (locate_selection) {
			proc_info *sel = find_pid(current_procs, proc_selected_pid);
			int loc = sel ? (int)sel->tree_index : 0;
			if (cfg_getI("proc_start") >= loc || cfg_getI("proc_start") <= loc - proc_select_max)
				cfg_force_int("proc_start", maxi(0, loc - 1));
			cfg_force_int("proc_selected", loc - cfg_getI("proc_start") + 1);
		}
	}
	proc_numpids = current_procs->n - proc_filter_found;
}
