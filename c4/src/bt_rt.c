/* bt_rt.c -- the part of C++'s library and fmt that btop uses (bt_rt.h).
   New for c4-btop; Apache License 2.0, as bt_rt.h says. */
#include "bt_rt.h"
#include <sys/stat.h>

/* ---- the frame arena: chunks, kept across resets ---- */
enum { CHUNK = 256 * 1024 };
typedef struct Chunk { struct Chunk *next; int size, used; char *mem; } Chunk;
static Chunk *chunks, *cur;
static int arena_peak;

void *xmalloc(int n) {
	void *p = calloc(1, (size_t)(n > 0 ? n : 1));
	if (!p) { fputs("btop: out of memory\n", stderr); exit(1); }
	return p;
}

void *xrealloc(void *p, int n) {
	p = realloc(p, (size_t)(n > 0 ? n : 1));
	if (!p) { fputs("btop: out of memory\n", stderr); exit(1); }
	return p;
}

void *tmp(int n) {
	Chunk *c;
	char *p;
	if (n < 0) n = 0;      /* never a negative length to memset (C4IX's is the host's) */
	n = (n + 7) & ~7;
	if (!n) n = 8;
	for (c = cur; c; c = c->next) {
		if (c->size - c->used >= n) break;
	}
	if (!c) {
		c = xmalloc((int)sizeof(Chunk));
		c->size = n > CHUNK ? n : CHUNK;
		c->mem = xmalloc(c->size);
		c->next = 0;
		if (cur) {
			Chunk *t = cur;
			while (t->next) t = t->next;
			t->next = c;
		}
		else chunks = c;
		if (!cur) cur = c;
	}
	cur = c;
	p = c->mem + c->used;
	c->used += n;
	memset(p, 0, (size_t)n);
	return p;
}

void tmp_reset(void) {
	Chunk *c;
	int u = tmp_used();
	if (u > arena_peak) arena_peak = u;
	for (c = chunks; c; c = c->next) c->used = 0;
	cur = chunks;
}

int tmp_used(void) {
	Chunk *c;
	int n = 0;
	for (c = chunks; c; c = c->next) n += c->used;
	return n;
}

char *tsn(const char *s, int n) {
	char *p;
	if (n < 0) n = 0;
	p = tmp(n + 1);
	if (n > 0) memcpy(p, s, (size_t)n);
	p[n] = 0;
	return p;
}

char *ts(const char *s) { return tsn(s, (int)strlen(s)); }

char *tcat(const char *a, ...) {
	va_list ap;
	const char *s;
	int n = 0;
	char *p, *q;
	va_start(ap, a);
	for (s = a; s; s = va_arg(ap, const char *)) n += (int)strlen(s);
	va_end(ap);
	p = q = tmp(n + 1);
	va_start(ap, a);
	for (s = a; s; s = va_arg(ap, const char *)) {
		int k = (int)strlen(s);
		memcpy(q, s, (size_t)k);
		q += k;
	}
	va_end(ap);
	*q = 0;
	return p;
}

char *tvf(const char *fmt, va_list ap) {
	va_list aq;
	int n;
	char *p;
	va_copy(aq, ap);
	n = vsnprintf(0, 0, fmt, aq);
	va_end(aq);
	if (n < 0) n = 0;
	p = tmp(n + 1);
	vsnprintf(p, (size_t)n + 1, fmt, ap);
	return p;
}

char *tf(const char *fmt, ...) {
	va_list ap;
	char *p;
	va_start(ap, fmt);
	p = tvf(fmt, ap);
	va_end(ap);
	return p;
}

char *trep(const char *s, int n) {
	int k = (int)strlen(s), i;
	char *p;
	if (n < 1 || !k) return tsn("", 0);
	p = tmp(k * n + 1);
	for (i = 0; i < n; i++) memcpy(p + i * k, s, (size_t)k);
	p[k * n] = 0;
	return p;
}

char *tsp(int n) {
	char *p;
	if (n < 0) n = 0;
	p = tmp(n + 1);
	memset(p, ' ', (size_t)n);
	p[n] = 0;
	return p;
}

char *tsub(const char *s, int pos, int n) {
	int k = (int)strlen(s);
	if (pos > k) pos = k;
	if (pos < 0) pos = 0;
	if (n < 0 || pos + n > k) n = k - pos;
	return tsn(s + pos, n);
}

char *tlower(const char *s) {
	char *p = ts(s), *q;
	for (q = p; *q; q++) if (*q >= 'A' && *q <= 'Z') *q = (char)(*q + 32);
	return p;
}

char *tupper(const char *s) {
	char *p = ts(s), *q;
	for (q = p; *q; q++) if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32);
	return p;
}

char *tcap(const char *s) {
	char *p = ts(s);
	if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
	return p;
}

/* to_string. Not printf's %lld: C4IX's 64-bit libc prints only the low 32
   bits of a %lld or %llu (2026-12-13). */
char *tu64(u64 v) {
	char b[24];
	int i = 23;
	b[i] = 0;
	do { b[--i] = (char)('0' + (int)(v % 10)); v /= 10; } while (v);
	return ts(b + i);
}

char *titoa(i64 v) {
	if (v < 0) return tcat("-", tu64((u64)0 - (u64)v), (char *)0);
	return tu64((u64)v);
}

char *xstrdup(const char *s) {
	int n = (int)strlen(s);
	char *p = xmalloc(n + 1);
	memcpy(p, s, (size_t)n + 1);
	return p;
}

void sset(char **dst, const char *v) {
	char *old = *dst;
	*dst = xstrdup(v ? v : "");
	free(old);
}

int seq(const char *a, const char *b) { return strcmp(a, b) == 0; }

int sstarts(const char *s, const char *pre) {
	return strncmp(s, pre, strlen(pre)) == 0;
}

int sends(const char *s, const char *suf) {
	int n = (int)strlen(s), k = (int)strlen(suf);
	return n >= k && strcmp(s + n - k, suf) == 0;
}

int sfind(const char *s, const char *sub) {
	const char *p = strstr(s, sub);
	return p ? (int)(p - s) : -1;
}

int scontains(const char *s, const char *sub) { return strstr(s, sub) != 0; }

int sfindc(const char *s, int c) {
	const char *p = strchr(s, c);
	return p ? (int)(p - s) : -1;
}

int srfindc(const char *s, int c) {
	const char *p = strrchr(s, c);
	return p ? (int)(p - s) : -1;
}

int is_in(const char *s, ...) {
	va_list ap;
	const char *t;
	int r = 0;
	va_start(ap, s);
	while ((t = va_arg(ap, const char *))) {
		if (!r && strcmp(s, t) == 0) r = 1;
	}
	va_end(ap);
	return r;
}

/* ---- Buf ---- */
void b_addn(Buf *b, const char *s, int n) {
	if (n <= 0 || !s) return;
	if (b->n + n + 1 > b->cap) {
		int c = b->cap ? b->cap : 64;
		while (c < b->n + n + 1) c *= 2;
		b->p = xrealloc(b->p, c);
		b->cap = c;
	}
	memcpy(b->p + b->n, s, (size_t)n);
	b->n += n;
	b->p[b->n] = 0;
}

void b_add(Buf *b, const char *s) { b_addn(b, s, (int)strlen(s)); }

void b_addc(Buf *b, int c) { char ch = (char)c; b_addn(b, &ch, 1); }

void b_cat(Buf *b, const char *a, ...) {
	va_list ap;
	const char *s;
	va_start(ap, a);
	for (s = a; s; s = va_arg(ap, const char *)) b_add(b, s);
	va_end(ap);
}

void b_f(Buf *b, const char *fmt, ...) {
	va_list ap;
	char *p;
	va_start(ap, fmt);
	p = tvf(fmt, ap);
	va_end(ap);
	b_add(b, p);
}

void b_clear(Buf *b) { b->n = 0; if (b->p) b->p[0] = 0; }

void b_free(Buf *b) { free(b->p); b->p = 0; b->n = 0; b->cap = 0; }

const char *b_str(Buf *b) { return b->p ? b->p : ""; }

char *b_tmp(Buf *b) { return tsn(b_str(b), b->n); }

char *b_take(Buf *b) {
	char *p = b->p ? b->p : xstrdup("");
	b->p = 0; b->n = 0; b->cap = 0;
	return p;
}

/* ---- vectors ---- */
void vgrow_(void **a, int *cap, int need, int size) {
	int c;
	if (need <= *cap) return;
	c = *cap ? *cap : 8;
	while (c < need) c *= 2;
	*a = xrealloc(*a, c * size);
	*cap = c;
}

void vll_trim(VecLL *v, int keep) {
	int drop;
	if (keep < 0) keep = 0;
	if (v->n <= keep) return;
	drop = v->n - keep;
	memmove(v->a, v->a + drop, (size_t)keep * sizeof(i64));
	v->n = keep;
}

int vs_index(VecS *v, const char *s) {
	int i;
	for (i = 0; i < v->n; i++) if (strcmp(v->a[i], s) == 0) return i;
	return v->n;
}

int vs_contains(VecS *v, const char *s) { return vs_index(v, s) < v->n; }

void vs_freeall(VecS *v) {
	int i;
	for (i = 0; i < v->n; i++) free(v->a[i]);
	vfree(*v);
}

VecS ssplit(const char *s, int delim) {
	VecS out;
	const char *p = s, *q;
	memset(&out, 0, sizeof out);
	while (*p) {
		q = strchr(p, delim);
		if (!q) q = p + strlen(p);
		if (q > p) vpush(out, tsn(p, (int)(q - p)));
		p = *q ? q + 1 : q;
	}
	return out;
}

/* ---- Map ---- */
static unsigned hash_(const char *s) {
	unsigned h = 2166136261u;
	while (*s) { h = (h ^ (unsigned char)*s++) * 16777619u; h &= 0xffffffffu; }
	return h;
}

MapE *map_find(Map *m, const char *key) {
	MapE *e;
	if (!m->nb) return 0;
	for (e = m->b[hash_(key) % (unsigned)m->nb]; e; e = e->next)
		if (strcmp(e->key, key) == 0) return e;
	return 0;
}

static void map_rehash(Map *m) {
	int nb = m->nb ? m->nb * 2 : 32, i;
	MapE **b = xmalloc(nb * (int)sizeof(MapE *)), *e, *n;
	for (i = 0; i < m->nb; i++) {
		for (e = m->b[i]; e; e = n) {
			unsigned h = hash_(e->key) % (unsigned)nb;
			n = e->next;
			e->next = b[h];
			b[h] = e;
		}
	}
	free(m->b);
	m->b = b;
	m->nb = nb;
}

MapE *map_add(Map *m, const char *key) {
	MapE *e = map_find(m, key);
	unsigned h;
	if (e) return e;
	if (m->n + 1 > m->nb) map_rehash(m);
	e = xmalloc((int)sizeof(MapE));
	e->key = xstrdup(key);
	h = hash_(key) % (unsigned)m->nb;
	e->next = m->b[h];
	m->b[h] = e;
	e->oprev = m->last;
	if (m->last) m->last->onext = e; else m->order = e;
	m->last = e;
	m->n++;
	return e;
}

void *map_get(Map *m, const char *key) { MapE *e = map_find(m, key); return e ? e->val : 0; }
i64 map_num(Map *m, const char *key) { MapE *e = map_find(m, key); return e ? e->num : 0; }
void map_set(Map *m, const char *key, void *val) { map_add(m, key)->val = val; }
void map_setn(Map *m, const char *key, i64 num) { map_add(m, key)->num = num; }
int map_has(Map *m, const char *key) { return map_find(m, key) != 0; }

void map_del(Map *m, const char *key) {
	MapE **pp, *e;
	if (!m->nb) return;
	for (pp = &m->b[hash_(key) % (unsigned)m->nb]; (e = *pp); pp = &e->next) {
		if (strcmp(e->key, key) == 0) {
			*pp = e->next;
			if (e->oprev) e->oprev->onext = e->onext; else m->order = e->onext;
			if (e->onext) e->onext->oprev = e->oprev; else m->last = e->oprev;
			free(e->key);
			free(e);
			m->n--;
			return;
		}
	}
}

void map_clear(Map *m, void (*freeval)(void *)) {
	MapE *e, *n;
	for (e = m->order; e; e = n) {
		n = e->onext;
		if (freeval && e->val) freeval(e->val);
		free(e->key);
		free(e);
	}
	free(m->b);
	memset(m, 0, sizeof *m);
}

/* ---- numbers ---- */
i64 stoll_(const char *s, int *ok) {
	char *end;
	i64 v;
	while (*s == ' ' || *s == '\t' || *s == '\n') s++;
	v = strtoll(s, &end, 10);
	if (ok) *ok = end != s;
	return v;
}

int stoi_(const char *s) { return (int)stoll_(s, 0); }

double stod_(const char *s) { return strtod(s, 0); }

int isint_(const char *s) {
	for (; *s; s++) if (*s < '0' || *s > '9') return 0;
	return 1;
}

/* ---- files ---- */
int file_exists(const char *path) {
	struct stat st;
	return stat(path, &st) == 0;
}

int is_dir(const char *path) {
	struct stat st;
	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

char *readfile_t(const char *path, const char *fallback) {
	FILE *f;
	Buf b;
	char line[4096];
	char *r;
	if (!file_exists(path)) return ts(fallback);
	f = fopen(path, "r");
	if (!f) return ts(fallback);
	memset(&b, 0, sizeof b);
	while (fgets(line, sizeof line, f)) {
		int k = (int)strlen(line);
		if (k && line[k - 1] == '\n') k--;
		b_addn(&b, line, k);
	}
	fclose(f);
	if (!b.n) { b_free(&b); return ts(fallback); }
	r = b_tmp(&b);
	b_free(&b);
	return r;
}

i64 clampll(i64 v, i64 lo, i64 hi) { return v < lo ? lo : v > hi ? hi : v; }
int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int maxi(int a, int b) { return a > b ? a : b; }
int mini(int a, int b) { return a < b ? a : b; }
