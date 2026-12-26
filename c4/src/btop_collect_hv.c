/* btop_collect_hv.c -- vmtop: btop in VM 0, the control C4IX of c4pc's
   hypervisor, showing the whole c4pc. New; not a translation of a btop file.

   Copyright 2026 the c4-btop authors. Licensed under the Apache License,
   Version 2.0 (the "License"); you may not use this file except in
   compliance with the License. You may obtain a copy of the License at
   http://www.apache.org/licenses/LICENSE-2.0

   vm_mode is set when btop runs as `vmtop` (or with --vm). The boxes are
   then the whole c4pc's (c4's docs/c4pc-vmtop.md):
   - cpu: c4pc's processors, from the hypervisor's HOST text (each
     processor's idle ms, pidleK, over its uptime);
   - mem: c4pc's memory (HOST's "memory N MB") and what its running
     machines hold (each one's INFO heap, swapslots, swapused); the disks
     stay VM 0's own, where the machines' images are kept;
   - net: each machine's card (INFO's net line: frames, bytes, drops) as an
     interface named "N name";
   - machines (vm_draw): every machine made, its state, share of its CPUs
     busy, CPUs, MB, word, address, and the age of its tasks;
   - proc: the chosen machine's tasks. VM 0's are btop's own
     (btop_collect_c4ix.c); a guest's are its kernel's task record, which
     the hypervisor keeps and hands VM 0 by C_TASKS (52).
   Every number of an update is read once, at its start (vm_collect), and
   the box collectors take theirs from that.

   VMTOP_FIXTURE=DIR reads the hypervisor's answers from files instead of
   its window (the tests): DIR/U/count, state.ID, info.ID, host, netinfo
   and tasks.ID (the C_TASKS answer, binary) for update U from 0, the
   highest U there is for an update past them. */
#include "btop.h"
#include <math.h>
#include <unistd.h>

/* libc's (sys.h): words, a long in either 64-bit model (plan-lp64) */
long __c4ix_sys(int num, long a, long b, long c);
enum { SYS_IOPERM = 244, UIOPERM_DEV = 2, C4I_HV = 0x400000 };
enum { HV_A0 = 0x564, HV_A1 = 0x568, HV_A2 = 0x56c, HV_A3 = 0x570, HV_CMD = 0x574, HV_RES = 0x578, HV_COUNT = 0x57c,
       HVC_UNSET = 0 - 1234567890 };
enum { C_STATE = 9, C_INFO = 10, C_HOST = 21, C_NETINFO = 28, C_TASKS = 52 };
enum { S_FREE = 0, S_MADE = 1, S_RUN = 2, S_HALT = 3, S_PAUSE = 4 };
enum { HVM = 16, TEXT_MAX = 4096, TASKS_HDR = 32, TASKS_MAX = 24576, TSK_HEAD = 64, TSK_ENTRY = 128, TSK_MAXT = 128 };

/* vm_mode, vm_box, vm_x... and vm_nrows are btop_draw.c's, so the drawing
   links without this file (c4/tests/b1) */

/* ---- the hypervisor's window, or the fixture ---- */
static const char *fixture;      /* VMTOP_FIXTURE, or 0 */
static int update_no = -1;       /* this update's number, from 0 */
static int hvc_records;          /* hvcall.h's: 0 not known, 1 records, 2 the registers */

/* hvcall.h's: a record of words (longs: 4 bytes at 32 bits, 8 at 64 in
   either model), one store of its address */
static int hv_call(int c, long a0, long a1, long a2, long a3) {
	long rec[6];
	if (hvc_records != 2) {
		rec[0] = c; rec[1] = a0; rec[2] = a1; rec[3] = a2; rec[4] = a3; rec[5] = HVC_UNSET;
		*(long *)HV_CMD = ((long)rec >> 2) | (1 << 31);
		if (hvc_records == 1 || rec[5] != HVC_UNSET) { hvc_records = 1; return (int)rec[5]; }
		hvc_records = 2;
	}
	*(long *)HV_A0 = a0; *(long *)HV_A1 = a1; *(long *)HV_A2 = a2; *(long *)HV_A3 = a3;
	*(long *)HV_CMD = c;
	return (int)*(long *)HV_RES;
}

/* the fixture's file NAME for this update: its bytes into BUF (MAX), their
   count, or -1 */
static int fx_read(const char *name, char *buf, int max) {
	int u, n;
	FILE *f;
	for (u = update_no < 0 ? 0 : update_no; u >= 0; u--) {
		char *path = tf("%s/%d/%s", fixture, u, name);
		if (!is_dir(tf("%s/%d", fixture, u))) continue;
		if (!(f = fopen(path, "rb"))) return -1;
		n = (int)fread(buf, 1, (size_t)max, f);
		fclose(f);
		return n;
	}
	return -1;
}

/* a text answer (INFO, HOST, NETINFO) into BUF, 0-ended: its length, or -1 */
static int ask_text(int c, int id, char *buf, int max) {
	int n;
	buf[0] = 0;
	if (fixture) {
		const char *name = c == C_INFO ? tf("info.%d", id) : c == C_HOST ? "host" : "netinfo";
		n = fx_read(name, buf, max - 1);
		if (n < 0) return -1;
		buf[n] = 0;
		return n;
	}
	if (c == C_INFO) n = hv_call(C_INFO, id, (long)buf, max, 0);
	else n = hv_call(c, (long)buf, max, 0, 0);
	if (n < 0) { buf[0] = 0; return -1; }
	buf[max - 1] = 0;
	return n;
}
static int ask_state(int id) {
	if (fixture) {
		char b[16];
		int n = fx_read(tf("state.%d", id), b, 15);
		if (n <= 0) return id == 0 ? S_RUN : S_FREE;
		b[n] = 0;
		return atoi(b);
	}
	return hv_call(C_STATE, id, 0, 0, 0);
}
static int ask_count(void) {
	if (fixture) {
		char b[16];
		int n = fx_read("count", b, 15);
		if (n <= 0) return 1;
		b[n] = 0;
		return clampi(atoi(b), 1, HVM);
	}
	return clampi((int)*(long *)HV_COUNT, 1, HVM);
}
/* C_TASKS for ID into BUF: the bytes, 0 none, -1 refused */
static int ask_tasks(int id, unsigned char *buf, int max) {
	if (fixture) return fx_read(tf("tasks.%d", id), (char *)buf, max);
	return hv_call(C_TASKS, id, (long)buf, max, 0);
}

/* ---- reading the answers ---- */
/* the value after "KEY " on a line of TEXT: a pointer into it, or 0 */
static const char *kval(const char *text, const char *key) {
	int k = (int)strlen(key);
	const char *p = text;
	while (p && *p) {
		if (!strncmp(p, key, (size_t)k) && p[k] == ' ') return p + k + 1;
		p = strchr(p, '\n');
		if (p) p++;
	}
	return 0;
}
static i64 knum(const char *text, const char *key, i64 def) {
	const char *v = kval(text, key);
	return v ? stoll_(v, 0) : def;
}
/* the word after "KEY " into OUT (MAX), "" if none: to the line's end, or the first blank when WORD */
static void kword(const char *text, const char *key, char *out, int max, int word) {
	const char *v = kval(text, key);
	int k = 0;
	if (v) while (v[k] && v[k] != '\n' && (!word || v[k] != ' ') && k < max - 1) { out[k] = v[k]; k++; }
	out[k] = 0;
}
/* the I-th number on a line from P: -1 if there are not so many */
static i64 nth(const char *p, int i) {
	char *e;
	i64 v = -1;
	while (p && i-- >= 0) {
		while (*p == ' ') p++;
		if (*p < '0' || *p > '9') return -1;
		v = strtoll(p, &e, 10);
		p = e;
	}
	return v;
}
/* the sum of the numbers of each "PREFIXk N" line (k a digit run), and how many */
static i64 ksum(const char *text, const char *prefix, int *count) {
	int k = (int)strlen(prefix), c = 0;
	i64 s = 0;
	const char *p = text, *q;
	while (p && *p) {
		if (!strncmp(p, prefix, (size_t)k) && p[k] >= '0' && p[k] <= '9') {
			q = p + k;
			while (*q >= '0' && *q <= '9') q++;
			if (*q == ' ') { s += stoll_(q + 1, 0); c++; }
		}
		p = strchr(p, '\n');
		if (p) p++;
	}
	if (count) *count = c;
	return s;
}
/* each "PREFIXk N" line's N into OUT[k] (MAX), the highest k + 1 */
static int kall(const char *text, const char *prefix, i64 *out, int max) {
	int k = (int)strlen(prefix), n = 0, i;
	const char *p = text, *q;
	while (p && *p) {
		if (!strncmp(p, prefix, (size_t)k) && p[k] >= '0' && p[k] <= '9') {
			i = (int)strtol(p + k, (char **)&q, 10);
			if (*q == ' ' && i >= 0 && i < max) { out[i] = stoll_(q + 1, 0); if (i + 1 > n) n = i + 1; }
		}
		p = strchr(p, '\n');
		if (p) p++;
	}
	return n;
}

static u64 g16(const unsigned char *p) { return (u64)p[0] | (u64)p[1] << 8; }
static u64 g32(const unsigned char *p) { return g16(p) | g16(p + 2) << 16; }
static u64 g64(const unsigned char *p) { return g32(p) | g32(p + 4) << 32; }
static i64 s32(const unsigned char *p) { u64 v = g32(p); return v & 0x80000000ULL ? (i64)v - 0x100000000LL : (i64)v; }

/* ---- the machines ---- */
typedef struct {
	int id, state, mb, cpus, bits, busy, hasnet, made;
	char name[40], addr[40], mode[16];
	i64 heap, heapused, swapslots, swapused;          /* KB, KB, 4 KB slots */
	i64 idle, old_idle, up_at;                        /* its CPUs' idle ms, summed; when */
	i64 rxb, txb, rxf, txf, drops;
	i64 tasks_age;                                    /* ms, -1 none */
	int reports;                                      /* 1: it puts task records */
} VmM;
static VmM vmm[HVM];
static int vm_count = 1, chosen = 0, chosen_changed = 0;
static char host_text[TEXT_MAX], info_text[TEXT_MAX];
static i64 host_up, old_host_up, pidle[64], old_pidle[64];
static int nproc = 1;
static unsigned char tasks_buf[TASKS_HDR + TASKS_MAX];
static int tasks_len;

int vm_chosen(void) { return chosen; }
/* the hypervisor's ms (HOST's uptime): the machines' counters are timed by it */
u64 hv_now_ms(void) { return (u64)host_up; }
int vm_rows(void) {
	int i, n = 0;
	for (i = 0; i < vm_count; i++) if (vmm[i].made) n++;
	return n;
}

static void parse_info(VmM *m, const char *t, i64 now) {
	i64 idle;
	const char *net;
	char w[40];
	kword(t, "name", w, sizeof m->name, 0);
	if (!seq(w, m->name)) {
		/* another machine at this id: nothing of the last one's kept */
		int id = m->id, st = m->state, made = m->made;
		memset(m, 0, sizeof *m);
		m->id = id; m->state = st; m->made = made;
	}
	strcpy(m->name, w);
	m->mb = (int)knum(t, "mb", 0);
	m->cpus = (int)knum(t, "cpus", 1);
	m->bits = (int)knum(t, "bits", 0);
	m->heap = knum(t, "heap", 0);
	m->heapused = knum(t, "heapused", 0);
	m->swapslots = knum(t, "swapslots", 0);
	m->swapused = knum(t, "swapused", 0);
	idle = ksum(t, "idle", 0);
	if (m->state == S_RUN && m->up_at > 0 && now > m->up_at && idle >= m->idle) {
		i64 all = (now - m->up_at) * (m->cpus > 0 ? m->cpus : 1);
		m->busy = (int)clampll(100 - (idle - m->idle) * 100 / (all > 0 ? all : 1), 0, 100);
	}
	else m->busy = m->state == S_RUN ? 0 : -1;
	m->idle = idle; m->up_at = now;
	if ((net = kval(t, "net"))) {
		m->hasnet = 1;
		m->rxf = nth(net, 0); m->txf = nth(net, 1); m->rxb = nth(net, 2); m->txb = nth(net, 3); m->drops = nth(net, 4);
	}
	else m->hasnet = 0;
	kword(t, "netip", m->addr, sizeof m->addr, 1);
	kword(t, "netmode", m->mode, sizeof m->mode, 1);
	if (seq(m->addr, "0.0.0.0")) m->addr[0] = 0;
}

/* the task record of the chosen guest: its header checked; 1 if there is one */
static int tasks_ok(void) {
	return tasks_len >= TASKS_HDR && !memcmp(tasks_buf, "HVT1", 4);
}

void vm_collect(int no_update) {
	int i;
	i64 now;
	if (no_update && update_no >= 0) return;
	update_no++;
	vm_count = ask_count();
	if (ask_text(C_HOST, 0, host_text, TEXT_MAX) < 0) host_text[0] = 0;
	old_host_up = host_up;
	memcpy(old_pidle, pidle, sizeof pidle);
	host_up = knum(host_text, "uptime", 0);
	nproc = kall(host_text, "pidle", pidle, 64);
	if (nproc < 1) nproc = 1;
	now = host_up;
	for (i = 0; i < vm_count && i < HVM; i++) {
		VmM *m = &vmm[i];
		int st = ask_state(i);
		m->id = i;
		if (i > 0 && st <= S_FREE) { m->made = 0; m->state = S_FREE; continue; }
		m->made = 1;
		m->state = i == 0 ? S_RUN : st;
		if (ask_text(C_INFO, i, info_text, TEXT_MAX) >= 0) parse_info(m, info_text, now);
		if (i == 0 && !m->name[0]) strcpy(m->name, "control");
		m->tasks_age = -1;
	}
	for (; i < HVM; i++) vmm[i].made = 0;
	if (chosen > 0 && (chosen >= vm_count || !vmm[chosen].made)) { chosen = 0; chosen_changed = 1; }
	/* a machine made or deleted: the boxes laid out again for the list's height */
	if (vm_rows() != vm_nrows) {
		if (update_no > 0) global_resized = 1;
		vm_nrows = vm_rows();
	}
	tasks_len = 0;
	if (chosen > 0) {
		tasks_len = ask_tasks(chosen, tasks_buf, (int)sizeof tasks_buf);
		if (tasks_len < 0) tasks_len = 0;
		if (tasks_ok()) {
			i64 put = (i64)g64(tasks_buf + 16), hvnow = (i64)g64(tasks_buf + 24);
			vmm[chosen].tasks_age = put > 0 && hvnow >= put ? hvnow - put : -1;
			vmm[chosen].reports = put > 0;
		}
	}
}

/* the next (STEP 1) or the last (-1) machine made: its tasks in the proc box */
void vm_choose(int step) {
	int i, k = chosen;
	for (i = 0; i < vm_count; i++) {
		k = (k + step + vm_count) % vm_count;
		if (vmm[k].made) break;
	}
	if (k != chosen) { chosen = k; chosen_changed = 1; }
}
/* the proc box's list belongs to another machine now: 1 once, then 0 */
int vm_take_changed(void) {
	int c = chosen_changed;
	chosen_changed = 0;
	return c;
}

/* ---- cpu: c4pc's processors ---- */
static cpu_info hv_cpu;
int hv_ncpu(void) {
	if (update_no < 0) vm_collect(0);
	return nproc;
}
char *hv_cpu_name(void) {
	char w[64], *s;
	if (update_no < 0) vm_collect(0);
	kword(host_text, "processor", w, sizeof w, 0);
	s = w[0] ? cpu_trim_name(w) : ts("c4pc");
	return tcat("c4pc: ", s, (char *)0);
}
char *hv_cpu_hz(void) {
	i64 mhz;
	if (update_no < 0) vm_collect(0);
	mhz = knum(host_text, "clock", 0);
	if (mhz <= 0) return ts("");
	if (mhz > 999) return tf("%.1f GHz", (double)mhz / 1000);
	return tf("%lld MHz", mhz);
}
cpu_info *hv_cpu_collect(int no_update) {
	cpu_info *cpu = &hv_cpu;
	i64 dt = host_up - old_host_up, all = 0;
	int i;
	if (no_update && cpu->cpu_percent[0].n) return cpu;
	for (i = 0; i < nproc; i++) {
		i64 busy = 0;
		while (cpu->core_percent.n <= i) { VecLL z; memset(&z, 0, sizeof z); vpush(cpu->core_percent, z); }
		if (old_host_up > 0 && dt > 0) busy = clampll(100 - (pidle[i] - old_pidle[i]) * 100 / dt, 0, 100);
		all += busy;
		vpush(cpu->core_percent.a[i], busy);
		vll_trim(&cpu->core_percent.a[i], 40);
	}
	all = nproc > 0 ? all / nproc : 0;
	vpush(cpu->cpu_percent[0], all);
	vll_trim(&cpu->cpu_percent[0], 400);
	vpush(*cpu_percent_of(cpu, "user"), all);
	vll_trim(cpu_percent_of(cpu, "user"), 400);
	vpush(*cpu_percent_of(cpu, "system"), 0);
	vll_trim(cpu_percent_of(cpu, "system"), 400);
	vpush(*cpu_percent_of(cpu, "idle"), 100 - all);
	vll_trim(cpu_percent_of(cpu, "idle"), 400);
	/* the load: how many machines run, as a load is how many want a CPU */
	{
		double run = 0;
		for (i = 0; i < vm_count; i++) if (vmm[i].made && vmm[i].state == S_RUN) run += 1;
		cpu->load_avg[0] = cpu->load_avg[1] = cpu->load_avg[2] = run;
	}
	if (nproc > shared_coreCount) { runner_coreNum_reset = 1; shared_coreCount = nproc; }
	return cpu;
}

/* ---- mem: c4pc's memory and its machines' ---- */
/* KB: c4pc's memory, and what its running machines hold (heap) and use */
void hv_mem_numbers(i64 *total, i64 *held, i64 *used, i64 *swap, i64 *swapused) {
	int i;
	*total = knum(host_text, "memory", 0) << 10;
	*held = *used = *swap = *swapused = 0;
	for (i = 0; i < vm_count; i++) {
		VmM *m = &vmm[i];
		if (!m->made || (m->state != S_RUN && m->state != S_PAUSE)) continue;
		*held += m->heap ? m->heap : (i64)m->mb << 10;
		*used += m->heapused;
		*swap += m->swapslots * 4;
		*swapused += m->swapused * 4;
	}
	if (*total < *held) *total = *held;
	if (*total <= 0) *total = 1;
}

/* ---- net: every machine's card ---- */
/* the interfaces' names: "N name" for each machine with a card */
void hv_net_list(VecS *names) {
	int i;
	vs_freeall(names);
	for (i = 0; i < vm_count; i++)
		if (vmm[i].made && vmm[i].hasnet) vpush(*names, xstrdup(tf("%d %s", i, vmm[i].name)));
}
/* IFACE's bytes in and out, its address; 0 if it has gone */
int hv_net_vals(const char *iface, u64 *vals, const char **ip, int *connected) {
	int id = atoi(iface);
	VmM *m;
	if (id < 0 || id >= vm_count) return 0;
	m = &vmm[id];
	if (!m->made || !m->hasnet) return 0;
	vals[0] = (u64)(m->rxb > 0 ? m->rxb : 0);
	vals[1] = (u64)(m->txb > 0 ? m->txb : 0);
	*ip = m->addr;
	*connected = m->state == S_RUN;
	return 1;
}

/* ---- proc: a guest's tasks, from its record ---- */
static VecProc guest_procs;
static i64 old_cap, old_gms = -1;

void hv_proc_reset(void) {
	int i;
	for (i = 0; i < guest_procs.n; i++) proc_info_free(&guest_procs.a[i]);
	guest_procs.n = 0;
	old_cap = 0; old_gms = -1;
	detail_reset(&proc_detailed);
	proc_detailed.last_pid = 0;
}

/* the field of entry E at OFF as a 0-ended string (LEN bytes at most) */
static char *estr(const unsigned char *e, int off, int len) {
	char *s = tmp(len + 1);
	int k;
	for (k = 0; k < len && e[off + k]; k++) s[k] = (char)(e[off + k] < 32 || e[off + k] > 126 ? '?' : e[off + k]);
	s[k] = 0;
	return s;
}

static void guest_details(i64 pid, i64 gms) {
	proc_info *p = 0;
	int i;
	for (i = 0; i < guest_procs.n; i++) if (guest_procs.a[i].pid == pid) { p = &guest_procs.a[i]; break; }
	if (!p) return;
	if (pid != proc_detailed.last_pid) {
		detail_reset(&proc_detailed);
		proc_detailed.last_pid = pid;
		proc_detailed.skip_smaps = 1;
	}
	proc_info_copy(&proc_detailed.entry, p);
	vpush(proc_detailed.cpu_percent, clampll((i64)round(proc_detailed.entry.cpu_p), 0, 100));
	vll_trim(&proc_detailed.cpu_percent, proc_width);
	sset(&proc_detailed.elapsed, sec_to_dhms((u64)(gms / 1000 - (i64)(p->cpu_s / 100) > 0 ? gms / 1000 - (i64)(p->cpu_s / 100) : 0), 0, 0));
	if ((int)strlen(proc_detailed.elapsed) > 8) proc_detailed.elapsed[strlen(proc_detailed.elapsed) - 3] = 0;
	if (!proc_detailed.parent || !*proc_detailed.parent)
		for (i = 0; i < guest_procs.n; i++)
			if ((u64)guest_procs.a[i].pid == p->ppid) { sset(&proc_detailed.parent, guest_procs.a[i].name); break; }
	sset(&proc_detailed.status, proc_state_name(p->state) ? proc_state_name(p->state) : "Unknown");
	vpush(proc_detailed.mem_bytes, (i64)p->mem);
	sset(&proc_detailed.memory, floating_humanizer(p->mem, 0, 0, 0, 0));
	if (proc_detailed.first_mem == -1 || proc_detailed.first_mem < vback(proc_detailed.mem_bytes) / 2) {
		proc_detailed.first_mem = vback(proc_detailed.mem_bytes) * 2;
		proc_redraw = 1;
	}
	vll_trim(&proc_detailed.mem_bytes, proc_width);
	sset(&proc_detailed.io_read, "");
	sset(&proc_detailed.io_write, "");
}

VecProc *hv_proc_collect(int no_update) {
	ProcCollect pc;
	int show_detailed = cfg_getB("show_detailed"), per_core = cfg_getB("proc_per_core"), detailed_pid = cfg_getI("detailed_pid");
	int got_detailed = 0, i, j, n = 0, head, entry, gcpu = 1;
	const unsigned char *r = tasks_buf + TASKS_HDR;
	int rlen = tasks_len - TASKS_HDR;
	i64 gms = 0, cpms = 0, cap = 0, idle_id = -1;
	VecLL found;
	proc_collect_begin(&pc);
	memset(&found, 0, sizeof found);
	if (no_update && guest_procs.n) {
		if (show_detailed && detailed_pid != proc_detailed.last_pid) guest_details(detailed_pid, old_gms);
		proc_collect_finish(&guest_procs, &pc, no_update, 0);
		return &guest_procs;
	}
	pc.should_filter = 1;
	if (tasks_ok() && rlen >= TSK_HEAD && !memcmp(r, "TSK1", 4)) {
		head = (int)g16(r + 4); entry = (int)g16(r + 6);
		n = (int)g32(r + 8);
		if (head < TSK_HEAD || entry < TSK_ENTRY || n < 0 || n > TSK_MAXT || head + n * entry > rlen) n = 0;
		gms = (i64)g32(r + 16);
		gcpu = (int)clampll((i64)g32(r + 24), 1, 64);
		cpms = (i64)g32(r + 28);
		idle_id = s32(r + 56);
	}
	else { head = TSK_HEAD; entry = TSK_ENTRY; }
	/* the guest's CPUs' cycles since its boot, all of them */
	cap = gms * (cpms > 0 ? cpms : 0) * gcpu;
	for (i = 0; i < n; i++) {
		const unsigned char *e = r + head + i * entry;
		i64 id = s32(e), parent = s32(e + 4), tgid = s32(e + 8), uid = s32(e + 16), nice = s32(e + 20);
		u64 memk = g32(e + 28), start = g32(e + 32), cpu_t = g64(e + 40) + g64(e + 48);
		int nthreads = 1, k;
		char state = (char)e[12];
		proc_info *p = 0;
		if (id == idle_id || seq(estr(e, 56, 16), "idle")) continue;
		if (tgid != id) continue;           /* a thread is its process's */
		for (k = 0; k < n; k++) {
			const unsigned char *t = r + head + k * entry;
			if (k != i && s32(t + 8) == id && s32(t) != id) { cpu_t += g64(t + 40) + g64(t + 48); nthreads++; }
		}
		vpush(found, id);
		for (j = 0; j < guest_procs.n; j++) if (guest_procs.a[j].pid == id) { p = &guest_procs.a[j]; break; }
		if (!p) {
			proc_info z;
			char *cmd = estr(e, 72, 56);
			proc_info_init(&z, id);
			sset(&z.name, estr(e, 56, 16));
			sset(&z.cmd, *cmd ? cmd : z.name);
			sset(&z.user, uid == 0 ? "root" : titoa(uid));
			z.cpu_s = start / 10;
			z.cpu_t = cpu_t;
			vpush(guest_procs, z);
			p = &vback(guest_procs);
		}
		p->threads = nthreads;
		p->ppid = (u64)(parent > 0 ? parent : 0);
		p->state = state == 'R' || state == 'S' || state == 'D' || state == 'T' || state == 'Z' ? state : '?';
		p->mem = memk << 10;
		p->p_nice = nice;
		/* a new record: its share of the guest's CPUs since the last; the same
		   record (the guest has not put another): the share as it was */
		if (gms != old_gms && cap > old_cap && old_gms >= 0) {
			int cmult = per_core ? gcpu : 1;
			p->cpu_p = (double)((u64)cmult * 1000 * (cpu_t >= p->cpu_t ? cpu_t - p->cpu_t : 0) / (u64)(cap - old_cap)) / 10.0;
			if (p->cpu_p > 100.0 * gcpu) p->cpu_p = 100.0 * gcpu;
		}
		{
			double since = gms > (i64)start && cpms > 0 ? (double)(gms - (i64)start) * cpms : 1;
			p->cpu_c = (double)cpu_t / since;
		}
		p->cpu_t = cpu_t;
		if (show_detailed && p->pid == detailed_pid) got_detailed = 1;
	}
	for (i = 0, j = 0; i < guest_procs.n; i++) {
		int seen = 0, k;
		for (k = 0; k < found.n; k++) if (found.a[k] == guest_procs.a[i].pid) { seen = 1; break; }
		if (seen) guest_procs.a[j++] = guest_procs.a[i];
		else proc_info_free(&guest_procs.a[i]);
	}
	guest_procs.n = j;
	if (show_detailed && got_detailed) guest_details(detailed_pid, gms);
	if (gms != old_gms) { old_gms = gms; old_cap = cap; }
	proc_collect_finish(&guest_procs, &pc, no_update, found.n ? &found : 0);
	vfree(found);
	return &guest_procs;
}

/* ---- starting ---- */
/* 1 if vmtop can run here: the fixture, or VM 0 with the window */
int vm_init(void) {
	fixture = getenv("VMTOP_FIXTURE");
	if (fixture && !*fixture) fixture = 0;
	if (fixture) return 1;
	/* the hypervisor's bit (C4I_HV) before the window is touched: a machine
	   without one may have nothing there, or fault */
	if (!(__c4_info() & C4I_HV)) {
		sset(&global_exit_error_msg, "vmtop: this is not VM 0 of c4pc's hypervisor (btop shows this machine)");
		return 0;
	}
	if (__c4ix_sys(SYS_IOPERM, UIOPERM_DEV, 0, 0) < 0) {
		sset(&global_exit_error_msg, "vmtop: the hypervisor's window is root's: run it as root, in VM 0");
		return 0;
	}
	if (*(long *)0x560 != 0 || hv_call(C_STATE, 0, 0, 0, 0) != S_RUN) {
		sset(&global_exit_error_msg, "vmtop: this is not VM 0 of c4pc's hypervisor (btop shows this machine)");
		return 0;
	}
	return 1;
}

/* ---- the machines box ---- */
static const char *state_word(const VmM *m) {
	if (m->id == 0) return "control";
	switch (m->state) {
	case S_RUN: return "running";
	case S_PAUSE: return "paused";
	case S_HALT: return "stopped";
	}
	return "made";
}

/* "as of" for the chosen machine's tasks */
char *vm_tasks_label(void) {
	VmM *m = &vmm[chosen];
	if (chosen == 0) return tf("tasks of %s", m->name);
	if (!tasks_ok() || !m->reports) return tf("%s does not report its tasks", m->name);
	if (m->state == S_PAUSE) return tf("tasks of %s when paused, %llds ago", m->name, m->tasks_age / 1000);
	if (m->tasks_age > 3000) return tf("tasks of %s as of %llds ago", m->name, m->tasks_age / 1000);
	return tf("tasks of %s", m->name);
}

char *vm_draw(int force_redraw, int data_same) {
	Buf out;
	int i, row = 0, w = vm_width - 2, x = vm_x + 1, y = vm_y + 1, rows = vm_height - 2, namew;
	char *line;
	(void)data_same;
	if (!vm_shown || vm_height < 3 || w < 20) return ts("");
	memset(&out, 0, sizeof out);
	if (force_redraw || vm_redraw) b_add(&out, vm_box ? vm_box : "");
	vm_redraw = 0;
	namew = maxi(6, w - 60);
	/* the header */
	line = tcat(ljust("ID", 3, 0, 0, 0), " ", ljust("Machine", namew, 0, 0, 0), " ", ljust("State", 8, 0, 0, 0), " ",
		rjust("CPU%", 5, 0, 0, 0), " ", rjust("CPUs", 4, 0, 0, 0), " ", rjust("MB", 5, 0, 0, 0), " ", rjust("Bits", 4, 0, 0, 0), " ",
		ljust("Address", 15, 0, 0, 0), " ", rjust("Age", 4, 0, 0, 0), (char *)0);
	b_cat(&out, mv_to(y, x), theme_c("title"), Fx_b, uresize(line, w, 0), Fx_ub, (char *)0);
	for (i = 0; i < vm_count && row < rows - 1; i++) {
		VmM *m = &vmm[i];
		const char *col;
		char *age;
		if (!m->made) continue;
		age = i == chosen && i > 0 && m->tasks_age >= 0 ? tf("%llds", m->tasks_age / 1000) : ts("");
		line = tcat(ljust(titoa(i), 3, 0, 0, 0), " ", ljust(m->name, namew, 0, 0, namew), " ", ljust(state_word(m), 8, 0, 0, 0), " ",
			rjust(m->busy >= 0 ? titoa(m->busy) : "-", 5, 0, 0, 0), " ", rjust(titoa(m->cpus), 4, 0, 0, 0), " ",
			rjust(titoa(m->mb), 5, 0, 0, 0), " ", rjust(m->bits ? titoa(m->bits) : "-", 4, 0, 0, 0), " ",
			ljust(m->addr[0] ? m->addr : "-", 15, 0, 0, 15), " ", rjust(age, 4, 0, 0, 0), (char *)0);
		line = ljust(uresize(line, w, 0), w, 0, 0, 0);
		if (i == chosen) b_cat(&out, mv_to(y + 1 + row, x), theme_c("selected_bg"), theme_c("selected_fg"), Fx_b, line, Fx_ub, Fx_reset, (char *)0);
		else {
			col = m->state == S_RUN || i == 0 ? theme_c("main_fg") : theme_c("inactive_fg");
			b_cat(&out, mv_to(y + 1 + row, x), col, line, Fx_reset, (char *)0);
		}
		row++;
	}
	for (; row < rows - 1; row++) b_cat(&out, mv_to(y + 1 + row, x), tsp(w), (char *)0);
	/* the chosen machine, on the box's bottom edge */
	{
		VmM *m = &vmm[chosen];
		const char *lc = chosen > 0 && m->tasks_age > 5000 && m->state == S_RUN ? global_fg_red : theme_c("title");
		char *label = uresize(vm_tasks_label(), maxi(4, w - 12), 0);
		b_cat(&out, mv_to(vm_y + vm_height - 1, vm_x + 1), theme_c("proc_box"), trep(Symbols_h_line, vm_width - 2), (char *)0);
		b_cat(&out, mv_to(vm_y + vm_height - 1, vm_x + 2), theme_c("proc_box"), Symbols_title_left, theme_c("hi_fg"), "<>",
			theme_c("proc_box"), Symbols_title_right, Symbols_title_left, lc, Fx_b, label, Fx_ub, theme_c("proc_box"), Symbols_title_right,
			Fx_reset, (char *)0);
	}
	mouse_map("<", vm_y + vm_height - 1, vm_x + 3, 1, 2);
	return b_tmp(&out);
}
