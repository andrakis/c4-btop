/* btop_collect_c4ix.c -- btop's collector for C4IX: new, modelled on btop's
   src/linux/btop_collect.cpp, which reads Linux's /proc; this reads C4IX's.

   Copyright 2026 the c4-btop authors; the shape and the arithmetic are
   btop's (Copyright 2021 Aristocratos). Licensed under the Apache License,
   Version 2.0 (the "License"); you may not use this file except in
   compliance with the License. You may obtain a copy of the License at
   http://www.apache.org/licenses/LICENSE-2.0

   Where the numbers come from (docs/c4ix-metrics.md in c4):
   - /proc/stat: "cpuN USER SYSTEM IDLE NAP" -- each CPU's cycles since boot
     (its tasks', the kernel's for them, its idle task's) and the ms it
     napped, while its counter stood still; "cpms N", cycles in a ms.
     Busy is user + system, idle is idle + nap (in cycles), as top and
     c4exporter take it. The "cpu" line btop reads first is their sum.
   - /proc/loadavg: Linux's form. /proc/uptime: Linux's form.
   - /proc/meminfo: "heap", "used", "free", "cached", "swap", "swapfree"
     (KB). Total is the heap; available is free + cached.
   - /proc/mounts ("hd0 /mnt/disk ext2 rw"), SYS_STATFS (block size,
     blocks, free blocks), /proc/diskstats ("hd0 READS SECTORS WRITES
     SECTORS"). / in memory is "ram", its size the heap.
   - SYS_NETCTL 0: the card's words (c4ix_net.h's NI_*), as c4exporter
     reads them: "net0", its address and bytes; "lo", no byte counts.
   - SYS_CPUSTAT: every task in one snapshot (cpustat.h): id, parent,
     state, cycles (its own and the kernel's for it), bytes held, name.
     Tasks have no owner (user "root"), and until the kernel keeps them, no
     arguments (the command is the name) and no start time. */
#include "btop.h"
#include <math.h>
#include <unistd.h>

/* libc's (its sys.h): the kernel takes and writes words, a long in either
   64-bit model (plan-lp64; an int is 4 bytes under c4lc -mlp64) */
long __c4ix_sys(int num, long a, long b, long c);
enum { SYS_CPUSTAT = 229, SYS_NICE = 243, SYS_STATFS = 251, SYS_NETCTL = 262, SYS_TASKARGS = 282, UNICE_ASK = 99, UNICE_NONE = -100 };
enum { NI_UP = 0, NI_MAC = 1, NI_IP = 7, NI_MASK = 8, NI_RX = 9, NI_RXB = 10, NI_TX = 11, NI_TXB = 12, NI_LO = 14, NI_WORDS = 24 };
enum { TS_READY = 1, TS_RUNNING = 2, TS_ZOMBIE = 3, TS_WAITING = 4, TS_BLOCKED = 5, TS_SLEEPING = 6, TS_VFORK = 7 };
enum { CPUSTAT_NAME = 16, CPU_MAXT = 128, CPUSTAT_CPUS = 16 };

/* the kernel's struct cpustat and struct cpustat_task (cpustat.h): its
   words are longs */
struct cpustat {
	long ntasks, ms, napms, idle;
	long long gone_user, gone_kernel;
	long heap, heapused, ncpu;
	long idles[CPUSTAT_CPUS];
	long cnap[CPUSTAT_CPUS];
	long long cbusy[CPUSTAT_CPUS];
	long long cidle[CPUSTAT_CPUS];
	long cpms, total;
};
struct cpustat_task {
	long id, parent, state, privs, nsyscalls;
	long long user, kernel;
	long mem, cpu;
	char name[CPUSTAT_NAME];
};
/* ... and since B2 of plan-btop.md (c4 c4pc-btop2): when each was made,
   and a thread's process, with SYS_TASKARGS for its command line */
struct cpustat_task2 {
	long id, parent, state, privs, nsyscalls;
	long long user, kernel;
	long mem, cpu, start, tgid;
	char name[CPUSTAT_NAME];
};

static int cpu_width_ = 0;   /* Cpu::width, Mem::width... for the deques' length: drawn widths */

/* ---- reading a /proc file whole ---- */
static char *slurp(const char *path) {
	FILE *f = fopen(path, "r");
	Buf b;
	char chunk[1024];
	int k;
	char *r;
	if (!f) return 0;
	memset(&b, 0, sizeof b);
	while ((k = (int)fread(chunk, 1, sizeof chunk, f)) > 0) b_addn(&b, chunk, k);
	fclose(f);
	r = b_tmp(&b);
	b_free(&b);
	return r;
}

/* the next number at *P, *P moved past it (not sscanf: C4IX's keeps only 32
   bits of a %lld, and a CPU's cycles pass 2^32 in seconds) */
static i64 num(const char **p) {
	char *e;
	i64 v;
	while (**p == ' ' || **p == '\t') (*p)++;
	v = strtoll(*p, &e, 10);
	if (e == *p) return -1;
	*p = e;
	return v;
}

/* the number after "KEY " at a line's start in TEXT, or DEF */
static i64 kv(const char *text, const char *key, i64 def) {
	int k = (int)strlen(key);
	const char *p = text;
	while (p && *p) {
		if (!strncmp(p, key, (size_t)k) && (p[k] == ' ' || p[k] == '\t')) return stoll_(p + k, 0);
		p = strchr(p, '\n');
		if (p) p++;
	}
	return def;
}

static char *ip_str(int ip) {
	return tf("%d.%d.%d.%d", (ip >> 24) & 255, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
}

double system_uptime(void) {
	char *s = slurp("/proc/uptime");
	if (!s) return 0;
	return strtod(s, 0);
}

static int cpms_now(void) {
	char *s = slurp("/proc/stat");
	return s ? (int)kv(s, "cpms", 0) : 0;
}

/* ======================================================================
   Cpu
   ====================================================================== */
static cpu_info current_cpu;
static VecLL core_old_totals, core_old_idles;
static i64 cpu_old_totals, cpu_old_idles, cpu_old_user, cpu_old_system, cpu_old_idle;

static char *normalize_frequency(double hz) {
	char *s;
	if (hz > 999999) {
		s = tf("%.1f", hz / 1000000);
		if (strlen(s) > 3) s[3] = 0;
		if (sends(s, ".")) s[strlen(s) - 1] = 0;
		return tcat(s, " THz", (char *)0);
	}
	else if (hz > 999) {
		s = tf("%.1f", hz / 1000);
		if (strlen(s) > 3) s[3] = 0;
		if (sends(s, ".")) s[strlen(s) - 1] = 0;
		return tcat(s, " GHz", (char *)0);
	}
	return tf("%.0f MHz", hz);
}

/* the clock the boot measured: cycles in a ms, so kHz; as MHz */
char *cpu_get_cpuHz(void) {
	int cpms;
	if (vm_mode) return hv_cpu_hz();
	cpms = cpms_now();
	if (cpms <= 1000) return ts("");
	return normalize_frequency((double)cpms / 1000);
}

static char *get_cpuName(void) {
	char *s, *p, *e, *name;
	if (vm_mode) return hv_cpu_name();
	s = slurp("/proc/cpuinfo");
	if (!s || !(p = strstr(s, "model name"))) return ts("c4m");
	p = strchr(p, ':');
	if (!p) return ts("c4m");
	p++;
	while (*p == ' ' || *p == '\t') p++;
	e = strchr(p, '\n');
	name = e ? tsn(p, (int)(e - p)) : ts(p);
	/* "c4m (libjs), 32-bit words" -> "c4m 32-bit": what fits the CPU box's
	   title, as btop's trim_name keeps a Linux CPU's model alone */
	if (strstr(name, "64-bit")) return ts("c4m 64-bit");
	if (strstr(name, "32-bit")) return ts("c4m 32-bit");
	return ts("c4m");
}

void cpu_update_core_mapping(void) {}

cpu_info *cpu_collect(int no_update) {
	cpu_info *cpu = &current_cpu;
	char *s, *p;
	int ncore = 0, i, cpms;
	i64 tot_user = 0, tot_sys = 0, tot_idle = 0;
	if (vm_mode) return runner_stopping ? &current_cpu : hv_cpu_collect(no_update);
	if (runner_stopping || (no_update && current_cpu.cpu_percent[0].n)) return cpu;
	if (cfg_getB("show_cpu_freq")) sset(&cpu_cpuHz, cpu_get_cpuHz());
	if ((s = slurp("/proc/loadavg"))) sscanf(s, "%lf %lf %lf", &cpu->load_avg[0], &cpu->load_avg[1], &cpu->load_avg[2]);
	s = slurp("/proc/stat");
	if (!s) return cpu;
	cpms = (int)kv(s, "cpms", 0);
	for (p = s; p && *p; ) {
		if (!strncmp(p, "cpu", 3) && p[3] >= '0' && p[3] <= '9') {
			i64 u, sy, id, nap, totals, idles, calc_totals, calc_idles;
			const char *q = p + 3;
			int n = (int)num(&q);
			u = num(&q); sy = num(&q); id = num(&q); nap = num(&q);
			if (n >= 0 && nap >= 0) {
				idles = id + nap * cpms;
				totals = u + sy + idles;
				tot_user += u; tot_sys += sy; tot_idle += idles;
				while (cpu->core_percent.n <= n) {
					VecLL z;
					memset(&z, 0, sizeof z);
					vpush(cpu->core_percent, z);
					vpush(core_old_totals, 0);
					vpush(core_old_idles, 0);
				}
				calc_totals = totals - core_old_totals.a[n];
				calc_idles = idles - core_old_idles.a[n];
				if (calc_totals < 1) calc_totals = 1;
				if (calc_idles < 0) calc_idles = 0;
				core_old_totals.a[n] = totals;
				core_old_idles.a[n] = idles;
				vpush(cpu->core_percent.a[n], clampll((i64)round((double)(calc_totals - calc_idles) * 100 / calc_totals), 0, 100));
				vll_trim(&cpu->core_percent.a[n], 40);
				if (n + 1 > ncore) ncore = n + 1;
			}
		}
		p = strchr(p, '\n');
		if (p) p++;
	}
	{
		/* the "cpu" line: every CPU's together */
		i64 totals = tot_user + tot_sys + tot_idle, idles = tot_idle;
		i64 calc_totals = totals - cpu_old_totals, calc_idles = idles - cpu_old_idles;
		static const char *names[3] = { "user", "system", "idle" };
		i64 vals[3], *old[3];
		if (calc_totals < 1) calc_totals = 1;
		if (calc_idles < 0) calc_idles = 0;
		cpu_old_totals = totals;
		cpu_old_idles = idles;
		vpush(cpu->cpu_percent[0], clampll((i64)round((double)(calc_totals - calc_idles) * 100 / calc_totals), 0, 100));
		vll_trim(&cpu->cpu_percent[0], cpu_width_ ? cpu_width_ * 2 : 400);
		vals[0] = tot_user; vals[1] = tot_sys; vals[2] = tot_idle;
		old[0] = &cpu_old_user; old[1] = &cpu_old_system; old[2] = &cpu_old_idle;
		for (i = 0; i < 3; i++) {
			VecLL *v = cpu_percent_of(cpu, names[i]);
			vpush(*v, clampll((i64)round((double)(vals[i] - *old[i]) * 100 / calc_totals), 0, 100));
			*old[i] = vals[i];
			vll_trim(v, cpu_width_ ? cpu_width_ * 2 : 400);
		}
	}
	if (ncore > shared_coreCount) {
		runner_coreNum_reset = 1;
		shared_coreCount = ncore;
	}
	return cpu;
}

/* ======================================================================
   Mem
   ====================================================================== */
static mem_info current_mem;
static u64 totalMem;
static u64 old_uptime_ms;

u64 mem_get_totalMem(void) {
	char *s;
	if (vm_mode) {
		i64 total, held, used, swap, swapused;
		hv_mem_numbers(&total, &held, &used, &swap, &swapused);
		return (u64)total << 10;
	}
	if (totalMem) return totalMem;
	tr("total: slurp");
	s = slurp("/proc/meminfo");
	totalMem = s ? (u64)kv(s, "heap", 0) << 10 : 0;
	/* plain c4m says nothing of its heap (no "heap" line): 1, not 0, to
	   divide by */
	if (!totalMem) totalMem = 1;
	return totalMem;
}

static void disk_io(mem_info *mem, double secs) {
	char *s = slurp("/proc/diskstats"), *p;
	MapE *e;
	mem_disk_ios = 0;
	MAP_EACH(&mem->disks, e) {
		disk_info *d = e->val;
		i64 rs = 0, ws = 0;
		int found = 0;
		for (p = s; p && *p && d->dev && *d->dev; ) {
			char dev[32];
			i64 r, rsec, w, wsec;
			const char *q = p;
			int k = 0;
			while (*q && *q != ' ' && k < 31) dev[k++] = *q++;
			dev[k] = 0;
			r = num(&q); rsec = num(&q); w = num(&q); wsec = num(&q);
			(void)r; (void)w;
			if (wsec >= 0 && seq(dev, d->dev)) {
				rs = rsec * 512; ws = wsec * 512; found = 1;
				break;
			}
			p = strchr(p, '\n');
			if (p) p++;
		}
		if (!found) continue;
		mem_disk_ios++;
		if (d->old_io[0] || d->old_io[1]) {
			i64 dr = rs - d->old_io[0], dw = ws - d->old_io[1];
			if (dr < 0) dr = 0;
			if (dw < 0) dw = 0;
			vpush(d->io_read, (i64)round((double)dr / secs));
			vpush(d->io_write, (i64)round((double)dw / secs));
			/* no busy time on C4IX: activity as bytes against 10 MiB/s */
			vpush(d->io_activity, clampll((i64)round((double)(dr + dw) / secs * 100 / (10 << 20)), 0, 100));
		}
		else {
			vpush(d->io_read, 0); vpush(d->io_write, 0); vpush(d->io_activity, 0);
		}
		d->old_io[0] = rs; d->old_io[1] = ws;
		vll_trim(&d->io_read, 400); vll_trim(&d->io_write, 400); vll_trim(&d->io_activity, 400);
	}
}

static void set_disk(mem_info *mem, const char *mount, const char *dev, const char *name, const char *fstype, i64 total, i64 fre) {
	disk_info *d = map_get(&mem->disks, mount);
	if (!d) {
		d = disk_new();
		map_set(&mem->disks, mount, d);
		vpush(mem->disks_order, xstrdup(mount));
	}
	sset(&d->dev, dev);
	sset(&d->name, name);
	sset(&d->fstype, fstype);
	d->total = total;
	d->free = fre;
	d->used = total - fre;
	d->used_percent = total > 0 ? (int)round((double)d->used * 100 / total) : 0;
	d->free_percent = total > 0 ? (int)round((double)d->free * 100 / total) : 0;
}

mem_info *mem_collect(int no_update) {
	mem_info *mem;
	int show_swap = cfg_getB("show_swap"), show_disks = cfg_getB("show_disks"), i;
	u64 tm;
	char *s;
	i64 heap, used, fre, cached, swap, swapfree;
	u64 vm0_heap, vm0_free;
	tr("mem: start");
	mem = &current_mem;
	tm = mem_get_totalMem();
	tr("mem: total");
	if (runner_stopping || (no_update && current_mem.percent[MEM_USED].n)) return mem;
	tr("mem: meminfo");
	s = slurp("/proc/meminfo");
	if (!s) return mem;
	heap = kv(s, "heap", 0); used = kv(s, "used", -1); fre = kv(s, "free", -1);
	cached = kv(s, "cached", 0); swap = kv(s, "swap", 0); swapfree = kv(s, "swapfree", 0);
	if (fre < 0) fre = used >= 0 ? heap - used : 0;
	vm0_heap = (u64)heap << 10; vm0_free = (u64)fre << 10;
	if (vm_mode) {
		/* vmtop: c4pc's memory; used, what its running machines were given;
		   swap, theirs together (VM 0's own stays its / below) */
		i64 total, held, hused, hswap, hswapused;
		hv_mem_numbers(&total, &held, &hused, &hswap, &hswapused);
		fre = total - held; cached = 0; swap = hswap; swapfree = hswap - hswapused;
		(void)hused;
	}
	mem->stats[MEM_FREE] = (u64)fre << 10;
	mem->stats[MEM_CACHED] = (u64)cached << 10;
	mem->stats[MEM_AVAILABLE] = mem->stats[MEM_FREE] + mem->stats[MEM_CACHED];
	mem->stats[MEM_SWAP_TOTAL] = (u64)swap << 10;
	mem->stats[MEM_SWAP_FREE] = (u64)swapfree << 10;
	mem->stats[MEM_USED] = tm - (mem->stats[MEM_AVAILABLE] <= tm ? mem->stats[MEM_AVAILABLE] : mem->stats[MEM_FREE]);
	if (mem->stats[MEM_SWAP_TOTAL] > 0) mem->stats[MEM_SWAP_USED] = mem->stats[MEM_SWAP_TOTAL] - mem->stats[MEM_SWAP_FREE];
	for (i = 0; i < 4; i++) {
		vpush(mem->percent[i], (i64)round((double)mem->stats[i] * 100 / tm));
		vll_trim(&mem->percent[i], 400);
	}
	if (show_swap && mem->stats[MEM_SWAP_TOTAL] > 0) {
		for (i = MEM_SWAP_USED; i <= MEM_SWAP_FREE; i++) {
			vpush(mem->percent[i], (i64)round((double)mem->stats[i] * 100 / mem->stats[MEM_SWAP_TOTAL]));
			vll_trim(&mem->percent[i], 400);
		}
		mem_has_swap = 1;
	}
	else mem_has_swap = 0;

	tr("mem: percents done");
	if (show_disks) {
		char *mounts = slurp("/proc/mounts"), *p;
		const char *filter = cfg_getS("disks_filter");
		int root_on_disk = 0, exclude = sstarts(filter, "exclude=");
		VecS fl = ssplit(exclude ? filter + 8 : filter, ' '), seen;
		u64 now = uptime_micros() / 1000;
		memset(&seen, 0, sizeof seen);
		for (p = mounts; p && *p; ) {
			char dev[32], at[256], type[16], rw[8];
			long fs[8];
			int k;
			type[0] = rw[0] = 0;
			if (sscanf(p, "%31s %255s %15s %7s", dev, at, type, rw) >= 2) {
				int keep = 1;
				if (seq(at, "/")) root_on_disk = 1;
				if (fl.n) keep = exclude ? !vs_contains(&fl, at) : vs_contains(&fl, at);
				tr(tcat("mem: mount ", at, (char *)0));
				memset(fs, 0, sizeof fs);
				if (keep && __c4ix_sys(SYS_STATFS, (long)at, (long)fs, 0) >= 0) {
					i64 bs = fs[0];
					const char *name = seq(at, "/") ? "root" : (strrchr(at, '/') ? strrchr(at, '/') + 1 : at);
					set_disk(mem, at, dev, name, type[0] ? type : "ext2", (i64)(unsigned)fs[1] * bs, (i64)(unsigned)fs[2] * bs);
					vpush(seen, ts(at));
				}
				(void)k;
			}
			p = strchr(p, '\n');
			if (p) p++;
		}
		tr("mem: root");
		if (!root_on_disk && (!fl.n || (exclude ? !vs_contains(&fl, "/") : vs_contains(&fl, "/")))) {
			set_disk(mem, "/", "", "root", "ramfs", (i64)vm0_heap, (i64)vm0_free);
			vpush(seen, ts("/"));
		}
		/* disks gone: out of the map and the order */
		for (i = 0; i < mem->disks_order.n; ) {
			if (!vs_contains(&seen, mem->disks_order.a[i])) {
				disk_free(map_get(&mem->disks, mem->disks_order.a[i]));
				map_del(&mem->disks, mem->disks_order.a[i]);
				free(mem->disks_order.a[i]);
				memmove(mem->disks_order.a + i, mem->disks_order.a + i + 1, (size_t)(mem->disks_order.n - i - 1) * sizeof(char *));
				mem->disks_order.n--;
			}
			else i++;
		}
		tr("mem: disk io");
		disk_io(mem, old_uptime_ms && now > old_uptime_ms ? (double)(now - old_uptime_ms) / 1000 : 1.0);
		old_uptime_ms = now;
		tr("mem: disks done");
		vfree(fl);
		vfree(seen);
	}
	return mem;
}

/* ======================================================================
   Net
   ====================================================================== */
static Map current_net;            /* iface -> net_info* */
static net_info empty_net;
static u64 timestamp;
static int max_count[2][2];

net_info *net_current(const char *iface) { return map_get(&current_net, iface); }

static net_info *net_of(const char *iface) {
	net_info *n = map_get(&current_net, iface);
	if (!n) { n = xmalloc((int)sizeof(net_info)); map_set(&current_net, iface, n); }
	return n;
}

net_info *net_collect(int no_update) {
	const char *config_iface = cfg_getS("net_iface");
	int net_sync = cfg_getB("net_sync"), net_auto = cfg_getB("net_auto"), i, d;
	u64 new_timestamp = vm_mode ? hv_now_ms() : time_ms();
	if (runner_stopping) return &empty_net;
	if (new_timestamp <= timestamp && !no_update) new_timestamp = timestamp + 1;
	if (!no_update) {
		long ni[NI_WORDS];
		memset(ni, 0, sizeof ni);
		vs_freeall(&net_interfaces);
		if (vm_mode) hv_net_list(&net_interfaces);   /* vmtop: every machine's card */
		else {
			if (__c4ix_sys(SYS_NETCTL, 0, (long)ni, NI_WORDS) >= 0 && ni[NI_UP]) vpush(net_interfaces, xstrdup("net0"));
			vpush(net_interfaces, xstrdup("lo"));
		}
		for (i = 0; i < net_interfaces.n; i++) {
			const char *iface = net_interfaces.a[i];
			net_info *netif = net_of(iface);
			u64 vals[2];
			const char *hip;
			int hcon;
			if (vm_mode) {
				vals[0] = vals[1] = 0; hip = ""; hcon = 0;
				hv_net_vals(iface, vals, &hip, &hcon);
				netif->connected = hcon;
				sset(&netif->ipv4, hip);
			}
			else if (seq(iface, "net0")) {
				netif->connected = ni[NI_UP] != 0;
				sset(&netif->ipv4, ni[NI_IP] ? ip_str(ni[NI_IP]) : "");
				vals[0] = (u64)(unsigned)ni[NI_RXB];
				vals[1] = (u64)(unsigned)ni[NI_TXB];
			}
			else {
				netif->connected = 1;
				sset(&netif->ipv4, "127.0.0.1");
				vals[0] = vals[1] = 0;
			}
			if (!netif->ipv6) netif->ipv6 = xstrdup("");
			for (d = 0; d < 2; d++) {
				net_stat *st = &netif->stat[d];
				VecLL *bw = &netif->bandwidth[d];
				u64 val = vals[d];
				if (val < st->last) { st->rollover += st->last; st->last = 0; }
				st->speed = (u64)round((double)(val - st->last) / ((double)(new_timestamp - timestamp) / 1000));
				if (st->speed > st->top) st->top = st->speed;
				if (st->offset > val + st->rollover) st->offset = 0;
				st->total = (val + st->rollover) - st->offset;
				st->last = val;
				vpush(*bw, (i64)st->speed);
				vll_trim(bw, 400);
				if (net_auto && net_selected_iface && seq(net_selected_iface, iface)) {
					if (net_sync && st->speed < netif->stat[!d].speed) continue;
					if (st->speed > net_graph_max[d]) {
						++max_count[d][0];
						if (max_count[d][1] > 0) --max_count[d][1];
					}
					else if (net_graph_max[d] > 10 << 10 && st->speed < net_graph_max[d] / 10) {
						++max_count[d][1];
						if (max_count[d][0] > 0) --max_count[d][0];
					}
				}
			}
		}
		timestamp = new_timestamp;
	}
	if (!net_interfaces.n) return &empty_net;
	if (!net_selected_iface || !*net_selected_iface || !vs_contains(&net_interfaces, net_selected_iface)) {
		max_count[0][0] = max_count[0][1] = max_count[1][0] = max_count[1][1] = 0;
		net_redraw = 1;
		if (net_auto) net_rescale = 1;
		if (*config_iface && vs_contains(&net_interfaces, config_iface)) sset(&net_selected_iface, config_iface);
		else {
			/* a connected interface, the busiest first */
			const char *best = 0;
			u64 bt = 0;
			for (i = 0; i < net_interfaces.n; i++) {
				net_info *n = net_of(net_interfaces.a[i]);
				u64 t = n->stat[0].total + n->stat[1].total;
				if (n->connected && (!best || t > bt)) { best = net_interfaces.a[i]; bt = t; }
			}
			sset(&net_selected_iface, best ? best : net_interfaces.a[0]);
		}
	}
	if (net_auto) {
		int sync = 0, sel;
		net_info *n = net_of(net_selected_iface);
		for (d = 0; d < 2; d++) {
			for (sel = 0; sel < 2; sel++) {
				if (net_rescale || max_count[d][sel] >= 5) {
					VecLL *bw = &n->bandwidth[d];
					i64 avg_speed;
					if (bw->n > 5) {
						int k;
						avg_speed = 0;
						for (k = bw->n - 5; k < bw->n; k++) avg_speed += bw->a[k];
						avg_speed /= 5;
					}
					else avg_speed = (i64)n->stat[d].speed;
					net_graph_max[d] = (u64)(avg_speed * (sel == 0 ? 1.3 : 3.0));
					if (net_graph_max[d] < (u64)10 << 10) net_graph_max[d] = (u64)10 << 10;
					max_count[d][0] = max_count[d][1] = 0;
					net_redraw = 1;
					if (net_sync) sync = 1;
					break;
				}
			}
			if (sync) {
				net_graph_max[!d] = net_graph_max[d];
				max_count[!d][0] = max_count[!d][1] = 0;
				break;
			}
		}
	}
	net_rescale = 0;
	return net_of(net_selected_iface);
}

/* ======================================================================
   Proc
   ====================================================================== */
static VecProc current_procs;
static u64 cputimes, old_cputimes;
static struct cpustat snap_h;
static struct cpustat_task snap_t[CPU_MAXT];
static struct cpustat_task2 snap_t2[CPU_MAXT];
static int has_taskargs = -1;      /* the kernel has SYS_TASKARGS (and the longer records) */

/* one task of the snapshot, in either form */
typedef struct { int id, parent, state, privs, mem, start, tgid; long long user, kernel; char name[CPUSTAT_NAME + 1]; } Snap;
static void snap_get(int i, Snap *o) {
	if (has_taskargs) {
		struct cpustat_task2 *t = &snap_t2[i];
		o->id = t->id; o->parent = t->parent; o->state = t->state; o->privs = t->privs; o->mem = t->mem;
		o->start = t->start; o->tgid = t->tgid; o->user = t->user; o->kernel = t->kernel;
		memcpy(o->name, t->name, CPUSTAT_NAME);
	}
	else {
		struct cpustat_task *t = &snap_t[i];
		o->id = t->id; o->parent = t->parent; o->state = t->state; o->privs = t->privs; o->mem = t->mem;
		o->start = 0; o->tgid = t->id; o->user = t->user; o->kernel = t->kernel;
		memcpy(o->name, t->name, CPUSTAT_NAME);
	}
	o->name[CPUSTAT_NAME] = 0;
}

static char state_char(int st) {
	switch (st) {
	case TS_READY: case TS_RUNNING: return 'R';
	case TS_ZOMBIE: return 'Z';
	case TS_WAITING: case TS_VFORK: return 'S';
	case TS_BLOCKED: return 'D';
	case TS_SLEEPING: return 'S';
	}
	return 'S';
}

int proc_set_priority(int pid, int priority) {
	/* C4IX's nice is -10 to 10; btop's -20 to 19 */
	int v = priority < -10 ? -10 : priority > 10 ? 10 : priority;
	return __c4ix_sys(SYS_NICE, pid, v, 0) != UNICE_NONE;
}

static void collect_details(i64 pid, u64 uptime) {
	proc_info *p = 0;
	int i;
	for (i = 0; i < current_procs.n; i++) if (current_procs.a[i].pid == pid) { p = &current_procs.a[i]; break; }
	if (!p) return;
	if (pid != proc_detailed.last_pid) {
		detail_reset(&proc_detailed);
		proc_detailed.last_pid = pid;
		proc_detailed.skip_smaps = 1;
	}
	proc_info_copy(&proc_detailed.entry, p);
	if (!cfg_getB("proc_per_core")) proc_detailed.entry.cpu_p *= shared_coreCount;
	vpush(proc_detailed.cpu_percent, clampll((i64)round(proc_detailed.entry.cpu_p), 0, 100));
	vll_trim(&proc_detailed.cpu_percent, proc_width);
	if (proc_detailed.entry.state != 'X') sset(&proc_detailed.elapsed, sec_to_dhms(uptime - (proc_detailed.entry.cpu_s / (u64)shared_clk_tck), 0, 0));
	else sset(&proc_detailed.elapsed, sec_to_dhms(proc_detailed.entry.death_time, 0, 0));
	if ((int)strlen(proc_detailed.elapsed) > 8) proc_detailed.elapsed[strlen(proc_detailed.elapsed) - 3] = 0;
	if (!*proc_detailed.parent) {
		for (i = 0; i < current_procs.n; i++)
			if ((u64)current_procs.a[i].pid == proc_detailed.entry.ppid) { sset(&proc_detailed.parent, current_procs.a[i].name); break; }
	}
	sset(&proc_detailed.status, proc_state_name(proc_detailed.entry.state) ? proc_state_name(proc_detailed.entry.state) : "Unknown");
	vpush(proc_detailed.mem_bytes, (i64)proc_detailed.entry.mem);
	sset(&proc_detailed.memory, floating_humanizer(proc_detailed.entry.mem, 0, 0, 0, 0));
	if (proc_detailed.first_mem == -1 || proc_detailed.first_mem < vback(proc_detailed.mem_bytes) / 2 || proc_detailed.first_mem > vback(proc_detailed.mem_bytes) * 4) {
		u64 m = (u64)vback(proc_detailed.mem_bytes) * 2, t = mem_get_totalMem();
		proc_detailed.first_mem = (i64)(m < t ? m : t);
		proc_redraw = 1;
	}
	vll_trim(&proc_detailed.mem_bytes, proc_width);
	sset(&proc_detailed.io_read, "");
	sset(&proc_detailed.io_write, "");
}

VecProc *proc_collect(int no_update) {
	ProcCollect pc;
	int show_detailed = cfg_getB("show_detailed"), pause_proc_list = cfg_getB("pause_proc_list");
	int per_core = cfg_getB("proc_per_core"), detailed_pid = cfg_getI("detailed_pid"), got_detailed = 0;
	VecLL found;
	double uptime = system_uptime();
	int cmult = per_core ? (int)shared_coreCount : 1, i, j, n;
	if (runner_stopping) return &current_procs;
	/* vmtop: another machine chosen, so another list; a guest's from its record */
	if (vm_mode && vm_take_changed()) {
		for (i = 0; i < current_procs.n; i++) proc_info_free(&current_procs.a[i]);
		current_procs.n = 0;
		hv_proc_reset();
		old_cputimes = 0;
	}
	if (vm_mode && vm_chosen() > 0) return hv_proc_collect(no_update);
	proc_collect_begin(&pc);
	memset(&found, 0, sizeof found);
	if (no_update && current_procs.n) {
		if (show_detailed && detailed_pid != proc_detailed.last_pid) collect_details(detailed_pid, (u64)round(uptime));
	}
	else {
		pc.should_filter = 1;
		/* which records the kernel writes: an older kernel kills a task for
		   a call it does not have, so SYS_TASKARGS is not tried. One
		   record, asked into a buffer marked past the older record's end
		   (60 bytes): B2's (68 bytes, with start and tgid, and
		   SYS_TASKARGS) writes the last of its name there. */
		if (has_taskargs < 0) {
			unsigned char *b = (unsigned char *)&snap_t2[0];
			int k;
			memset(b, 127, sizeof(struct cpustat_task2));
			has_taskargs = 0;
			if (__c4ix_sys(SYS_CPUSTAT, (long)&snap_h, (long)b, 1) >= 1)
				for (k = (int)sizeof(struct cpustat_task); k < (int)sizeof(struct cpustat_task2); k++)
					if (b[k] != 127) has_taskargs = 1;
		}
		n = __c4ix_sys(SYS_CPUSTAT, (long)&snap_h, has_taskargs ? (long)snap_t2 : (long)snap_t, CPU_MAXT);
		if (n < 0) n = 0;
		/* the machine's cycles since boot: every CPU's busy and idle, with the naps */
		cputimes = 0;
		for (i = 0; i < (snap_h.ncpu > 0 ? snap_h.ncpu : 1) && i < CPUSTAT_CPUS; i++)
			cputimes += (u64)(snap_h.cbusy[i] + snap_h.cidle[i]) + (u64)snap_h.cnap[i] * (u64)(snap_h.cpms > 0 ? snap_h.cpms : 0);
		for (i = 0; i < n; i++) {
			Snap tt, *t = &tt;
			proc_info *p = 0;
			u64 cpu_t;
			int is_idle = 0, k, nthreads = 1;
			snap_get(i, t);
			for (j = 0; j < CPUSTAT_CPUS && j < (snap_h.ncpu > 0 ? snap_h.ncpu : 1); j++) if (snap_h.idles[j] == t->id) is_idle = 1;
			if (t->id == snap_h.idle || is_idle) continue;
			/* a thread is its process's, as Linux's /proc lists them: its
			   cycles and its count go to the process */
			if (t->tgid != t->id) continue;
			for (k = 0; k < n; k++) {
				Snap th;
				if (k == i) continue;
				snap_get(k, &th);
				if (th.tgid == t->id && th.id != t->id) { t->user += th.user; t->kernel += th.kernel; nthreads++; }
			}
			vpush(found, t->id);
			for (j = 0; j < current_procs.n; j++) if (current_procs.a[j].pid == t->id) { p = &current_procs.a[j]; break; }
			if (!p) {
				proc_info z;
				char name[CPUSTAT_NAME + 1];
				if (pause_proc_list) continue;
				proc_info_init(&z, t->id);
				memcpy(name, t->name, CPUSTAT_NAME);
				name[CPUSTAT_NAME] = 0;
				sset(&z.name, name);
				sset(&z.cmd, name);
				if (has_taskargs) {
					char args[256];
					if (__c4ix_sys(SYS_TASKARGS, t->id, (long)args, (long)sizeof args) > 0) sset(&z.cmd, args);
				}
				sset(&z.user, t->privs ? "root" : "kernel");
				/* its start in Linux's ticks (clk_tck 100) since boot: the
				   machine's ms / 10, 0 (boot) where the kernel does not say */
				z.cpu_s = (u64)(t->start > 0 ? t->start : 0) / 10;
				z.cpu_t = (u64)(t->user + t->kernel);   /* as btop's first read: nothing used yet */
				vpush(current_procs, z);
				p = &vback(current_procs);
			}
			p->threads = nthreads;
			p->ppid = (u64)(t->parent > 0 ? t->parent : 0);
			p->state = state_char(t->state);
			p->mem = (u64)(unsigned)t->mem;
			p->p_nice = t->privs ? __c4ix_sys(SYS_NICE, t->id, UNICE_ASK, 0) : 0;
			if (p->p_nice == UNICE_NONE) p->p_nice = 0;
			cpu_t = (u64)(t->user + t->kernel);
			/* btop's: whole numbers divided, then tenths */
			p->cpu_p = (double)((u64)cmult * 1000 * (cpu_t - p->cpu_t) / (cputimes - old_cputimes > 1 ? cputimes - old_cputimes : 1)) / 10.0;
			if (p->cpu_p < 0) p->cpu_p = 0;
			if (p->cpu_p > 100.0 * shared_coreCount) p->cpu_p = 100.0 * shared_coreCount;
			/* cumulative: its cycles over a CPU's since it started (cputimes
			   is every CPU's since boot) */
			{
				double since = (double)cputimes / shared_coreCount;
				if (t->start > 0 && snap_h.ms > t->start && snap_h.cpms > 0) since = (double)(snap_h.ms - t->start) * snap_h.cpms;
				p->cpu_c = (double)cpu_t / (since > 1 ? since : 1);
			}
			p->cpu_t = cpu_t;
			if (show_detailed && !got_detailed && p->pid == detailed_pid) got_detailed = 1;
		}
		if (!pause_proc_list) {
			for (i = 0, j = 0; i < current_procs.n; i++) {
				int seen = 0, k;
				for (k = 0; k < found.n; k++) if (found.a[k] == current_procs.a[i].pid) { seen = 1; break; }
				if (seen) current_procs.a[j++] = current_procs.a[i];
				else proc_info_free(&current_procs.a[i]);
			}
			current_procs.n = j;
		}
		else {
			for (i = 0; i < current_procs.n; i++) {
				proc_info *r = &current_procs.a[i];
				int seen = 0, k;
				for (k = 0; k < found.n; k++) if (found.a[k] == r->pid) { seen = 1; break; }
				if (!seen) {
					if (r->state != 'X') r->death_time = (u64)round(uptime) - (r->cpu_s / (u64)shared_clk_tck);
					r->state = 'X';
					if (!cfg_getB("keep_dead_proc_usage")) { r->cpu_p = 0.0; r->mem = 0; }
				}
			}
		}
		if (show_detailed && got_detailed) collect_details(detailed_pid, (u64)round(uptime));
		else if (show_detailed && !got_detailed && proc_detailed.status && !seq(proc_detailed.status, "Dead")) {
			sset(&proc_detailed.status, "Dead");
			proc_redraw = 1;
		}
		old_cputimes = cputimes;
	}
	proc_collect_finish(&current_procs, &pc, no_update, found.n ? &found : 0);
	vfree(found);
	return &current_procs;
}

/* ======================================================================
   Shared::init
   ====================================================================== */
void shared_init(void) {
	char *s = slurp("/proc/stat"), *p;
	int ncpu = 0, i;
	for (p = s; p && *p; ) {
		if (!strncmp(p, "cpu", 3) && p[3] >= '0' && p[3] <= '9') ncpu++;
		p = strchr(p, '\n');
		if (p) p++;
	}
	if (vm_mode) ncpu = hv_ncpu();   /* vmtop: c4pc's processors */
	shared_coreCount = ncpu > 0 ? ncpu : 1;
	shared_page_size = 4096;
	shared_clk_tck = 100;
	for (i = 0; i < shared_coreCount; i++) {
		VecLL z;
		memset(&z, 0, sizeof z);
		vpush(current_cpu.core_percent, z);
		vpush(core_old_totals, 0);
		vpush(core_old_idles, 0);
	}
	detail_reset(&proc_detailed);
	proc_detailed.last_pid = 0;
	tr("init: cpu");
	cpu_collect(0);
	runner_coreNum_reset = 0;
	vs_freeall(&cpu_available_fields);
	vpush(cpu_available_fields, xstrdup("Auto"));
	vpush(cpu_available_fields, xstrdup("total"));
	vpush(cpu_available_fields, xstrdup("user"));
	vpush(cpu_available_fields, xstrdup("system"));
	vpush(cpu_available_fields, xstrdup("idle"));
	tr("init: name");
	sset(&cpu_cpuName, get_cpuName());
	cpu_got_sensors = 0;
	cpu_has_battery = 0;
	cpu_supports_watts = 0;
	tr("init: mem");
	mem_collect(0);
	tr("init: done");
	(void)cpu_width_;
}
