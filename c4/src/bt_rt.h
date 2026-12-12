/* bt_rt.h -- the part of C++'s library and fmt that btop uses, in C, for
   c4-btop: btop (https://github.com/aristocratos/btop) translated to C for
   C4IX. This file is new; it is not a translation of a btop file.

   Copyright 2026 the c4-btop authors. Licensed under the Apache License,
   Version 2.0 (the "License"); you may not use this file except in
   compliance with the License. You may obtain a copy of the License at
   http://www.apache.org/licenses/LICENSE-2.0

   btop's strings are std::string values. Here a string is a char * ending
   in a 0, and who owns it is said by where it came from:
   - t*() functions return a temporary, from the frame arena. Every
     temporary is gone at the next tmp_reset(), which btop's loop calls once
     an update has been drawn. Never keep a temporary past that.
   - x*() functions and sset() return memory from malloc, kept until freed.
   A Buf is std::string used to build one: appended to, then kept or copied.
   VEC(T) is std::vector<T> and deque<T>; Map is unordered_map<string, ...>. */
#ifndef BT_RT_H
#define BT_RT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

typedef long long i64;
typedef unsigned long long u64;

/* ---- temporaries: the frame arena ---- */
void *tmp(int n);                       /* n bytes, 8-aligned, zeroed */
void tmp_reset(void);
int tmp_used(void);                     /* bytes in use, for the debug line */
char *ts(const char *s);                /* a copy */
char *tsn(const char *s, int n);        /* the first n bytes */
char *tcat(const char *a, ...);         /* a, then each argument up to a 0 */
char *tf(const char *fmt, ...);         /* printf's */
char *tvf(const char *fmt, va_list ap);
char *trep(const char *s, int n);       /* s n times (btop's operator*) */
char *tsp(int n);                       /* n spaces (string(n, ' ')) */
char *tsub(const char *s, int pos, int n); /* substr(pos, n); n < 0: to the end */
char *tlower(const char *s);
char *tupper(const char *s);
char *tcap(const char *s);              /* capitalize */
char *titoa(i64 v);                     /* to_string */
char *tu64(u64 v);                      /* to_string of an unsigned */

/* ---- kept strings ---- */
char *xstrdup(const char *s);
void sset(char **dst, const char *v);   /* free *dst, keep a copy of v */
void *xmalloc(int n);                   /* zeroed; exits when memory is out */
void *xrealloc(void *p, int n);

/* ---- comparisons ---- */
int seq(const char *a, const char *b);             /* == */
int sstarts(const char *s, const char *pre);       /* starts_with */
int sends(const char *s, const char *suf);         /* ends_with */
int scontains(const char *s, const char *sub);     /* contains / find != npos */
int sfind(const char *s, const char *sub);         /* find: index or -1 */
int sfindc(const char *s, int c);                  /* find(char) */
int srfindc(const char *s, int c);                 /* rfind(char) */
int is_in(const char *s, ...);                     /* Tools::is_in, list ends in 0 */

/* ---- a string being built ---- */
typedef struct { char *p; int n, cap; } Buf;
void b_addn(Buf *b, const char *s, int n);
void b_add(Buf *b, const char *s);
void b_addc(Buf *b, int c);
void b_cat(Buf *b, const char *a, ...);            /* each argument, up to a 0 */
void b_f(Buf *b, const char *fmt, ...);
void b_clear(Buf *b);                              /* empty, memory kept */
void b_free(Buf *b);
const char *b_str(Buf *b);                         /* its text (0-ended) */
char *b_tmp(Buf *b);                               /* a temporary copy */
char *b_take(Buf *b);                              /* the kept text; b empty */

/* ---- vectors and deques ---- */
#define VEC(T) struct { T *a; int n, cap; }
void vgrow_(void **a, int *cap, int need, int size);
#define vreserve(v, k) vgrow_((void **)&(v).a, &(v).cap, (k), (int)sizeof(*(v).a))
#define vpush(v, x) do { if ((v).n >= (v).cap) vreserve(v, (v).n + 1); (v).a[(v).n++] = (x); } while (0)
#define vpop_front(v) do { if ((v).n > 0) { memmove((v).a, (v).a + 1, (size_t)((v).n - 1) * sizeof(*(v).a)); (v).n--; } } while (0)
#define vpush_front(v, x) do { if ((v).n >= (v).cap) vreserve(v, (v).n + 1); memmove((v).a + 1, (v).a, (size_t)(v).n * sizeof(*(v).a)); (v).a[0] = (x); (v).n++; } while (0)
#define vback(v) ((v).a[(v).n - 1])
#define vfree(v) do { free((v).a); (v).a = 0; (v).n = 0; (v).cap = 0; } while (0)
#define vclear(v) ((v).n = 0)

typedef VEC(i64) VecLL;           /* deque<long long> */
typedef VEC(int) VecI;
typedef VEC(char *) VecS;         /* vector<string>; who owns the strings is said where used */
typedef VEC(double) VecD;

void vll_trim(VecLL *v, int keep);      /* drop from the front until at most keep */
int vs_index(VecS *v, const char *s);   /* v_index: n if absent */
int vs_contains(VecS *v, const char *s);
void vs_freeall(VecS *v);               /* free each (kept) string, then the vector */

VecS ssplit(const char *s, int delim);  /* Tools::ssplit: temporaries, empty parts dropped */

/* ---- a map from strings ---- */
typedef struct MapE { char *key; void *val; i64 num; struct MapE *next, *onext, *oprev; } MapE;
typedef struct { MapE **b; int nb, n; MapE *order, *last; } Map;
/* entries keep the order they were made in (o_next), for iteration */
MapE *map_find(Map *m, const char *key);
MapE *map_add(Map *m, const char *key);        /* found or made (val 0, num 0) */
void *map_get(Map *m, const char *key);        /* val, or 0 */
i64 map_num(Map *m, const char *key);          /* num, or 0 */
void map_set(Map *m, const char *key, void *val);
void map_setn(Map *m, const char *key, i64 num);
int map_has(Map *m, const char *key);
void map_del(Map *m, const char *key);         /* the entry's val is not freed */
void map_clear(Map *m, void (*freeval)(void *));
#define MAP_EACH(m, e) for (e = (m)->order; e; e = e->onext)

/* ---- numbers from text ---- */
i64 stoll_(const char *s, int *ok);     /* std::stoll: ok 0 when no number */
int stoi_(const char *s);               /* std::stoi without the throw: 0 */
double stod_(const char *s);
int isint_(const char *s);              /* Tools::isint: digits only */

/* ---- files ---- */
char *readfile_t(const char *path, const char *fallback); /* Tools::readfile: the lines joined, a temporary */
int file_exists(const char *path);
int is_dir(const char *path);

i64 clampll(i64 v, i64 lo, i64 hi);
int clampi(int v, int lo, int hi);
int maxi(int a, int b);
int mini(int a, int b);
#endif
