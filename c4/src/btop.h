/* btop.h -- c4-btop's declarations: btop's headers (btop_tools.hpp,
   btop_theme.hpp, btop_config.hpp, btop_log.hpp, btop_shared.hpp,
   btop_draw.hpp, btop_input.hpp, btop_menu.hpp) translated to C, in one.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   Names: btop's Namespace::name is namespace_name here (Tools::ulen is
   ulen, as Tools is everywhere; Theme::c is theme_c; Config::getB is
   cfg_getB). A function returning std::string returns a temporary
   (bt_rt.h); one that btop keeps across updates is kept with sset(). */
#ifndef BTOP_H
#define BTOP_H
#include "bt_rt.h"

#define BTOP_VERSION "1.4.8"

/* ---- Global (btop.cpp, btop_shared.hpp) ---- */
extern const char *global_banner_src[6][2];
extern char *global_overlay, *global_clock, *global_exit_error_msg, *global_banner;
extern const char *global_fg_white, *global_fg_green, *global_fg_red;
extern int global_quitting, global_thread_exception, global_resized, global_init_conf;
extern int global_should_quit, global_should_sleep, global_reload_conf, global_debug;
extern u64 global_start_time;
extern int global_real_uid, global_set_uid;
void clean_quit(int sig);
void term_resize(int force);

/* ---- Fx, Mv (btop_tools.hpp) ---- */
extern const char *Fx_e, *Fx_b, *Fx_ub, *Fx_d, *Fx_ud, *Fx_i, *Fx_ui, *Fx_ul, *Fx_uul;
extern const char *Fx_bl, *Fx_ubl, *Fx_s, *Fx_us, *Fx_reset_base;
extern char *Fx_reset;                      /* reset_base + the theme's fg and bg */
char *fx_uncolor(const char *s);            /* colours and styles taken out */
char *mv_to(int line, int col);
char *mv_r(int x);
char *mv_l(int x);
char *mv_u(int x);
char *mv_d(int x);
extern const char *Mv_save, *Mv_restore;

/* ---- Term ---- */
extern int term_initialized, term_width, term_height;
extern char *term_fg, *term_bg, *term_current_tty;
extern const char *term_hide_cursor, *term_show_cursor, *term_alt_screen, *term_normal_screen;
extern const char *term_clear, *term_clear_end, *term_clear_begin, *term_mouse_on, *term_mouse_off;
extern const char *term_mouse_direct_on, *term_mouse_direct_off, *term_sync_start, *term_sync_end;
int term_refresh(int only_check);
void term_get_min_size(const char *boxes, int *w, int *h);
int term_init(void);
void term_restore(void);

/* ---- Tools ---- */
int wide_ulen(const char *s);
int ulen(const char *s, int wide);
char *uresize(const char *s, int len, int wide);
char *luresize(const char *s, int len, int wide);
char *s_replace(const char *s, const char *from, const char *to);
char *replace_ascii_control(const char *s, int replacement);
int s_contains_ic(const char *s, const char *find);
int isbool(const char *s);
int stobool(const char *s);
char *ltrim(const char *s, const char *t);
char *rtrim(const char *s, const char *t);
char *trim(const char *s, const char *t);
char *ljust(const char *s, int x, int utf, int wide, int limit);
char *rjust(const char *s, int x, int utf, int wide, int limit);
char *cjust(const char *s, int x, int utf, int wide, int limit);
char *trans(const char *s);
char *sec_to_dhms(u64 seconds, int no_days, int no_seconds);
char *floating_humanizer(u64 value, int shorten, int start, int bit, int per_second);
char *strf_time(const char *strf);
char *hostname_(void);
char *username_(void);
u64 time_s(void);
u64 time_ms(void);
u64 time_micros(void);
u64 uptime_micros(void);
void sleep_ms(int ms);
void celsius_to(i64 celsius, const char *scale, i64 *out, const char **unit);
double system_uptime(void);               /* the collector's */
int utf8_next(const char *s, int *i);     /* the code point at s[*i], *i moved past it */
int widechar_wcwidth(int c);              /* wcwidth.c */

/* ---- Logger (btop_log.hpp) ---- */
enum { LOG_DISABLED = 0, LOG_ERROR = 1, LOG_WARNING = 2, LOG_INFO = 3, LOG_DEBUG = 4 };
extern const char *logger_log_levels[5];
void logger_init(const char *path);
void logger_set_log_level(int level);
void logger_set_log_level_s(const char *level);
int logger_enabled(int level);
void logger_write(int level, const char *fmt, ...);
#define logger_error(...) do { if (logger_enabled(LOG_ERROR)) logger_write(LOG_ERROR, __VA_ARGS__); } while (0)
#define logger_warning(...) do { if (logger_enabled(LOG_WARNING)) logger_write(LOG_WARNING, __VA_ARGS__); } while (0)
#define logger_info(...) do { if (logger_enabled(LOG_INFO)) logger_write(LOG_INFO, __VA_ARGS__); } while (0)
#define logger_debug(...) do { if (logger_enabled(LOG_DEBUG)) logger_write(LOG_DEBUG, __VA_ARGS__); } while (0)

/* ---- Theme (btop_theme.hpp) ---- */
extern char *theme_dir, *theme_user_dir, *theme_custom_dir;
extern VecS theme_themes;                 /* kept strings: "Default", "TTY", then paths */
char *theme_hex_to_color(const char *hexa, int t_to_256, const char *depth);
char *theme_dec_to_color(int r, int g, int b, int t_to_256, const char *depth);
void theme_updateThemes(void);
void theme_setTheme(void);
const char *theme_c(const char *name);    /* colors.at(name) */
const char **theme_g(const char *name);   /* gradients.at(name): 101 escapes */
const int *theme_dec(const char *name);   /* rgbs.at(name): r, g, b */

/* ---- Config (btop_config.hpp) ---- */
extern char *cfg_conf_dir, *cfg_conf_file, *cfg_validError;
extern const char *cfg_valid_graph_symbols[], *cfg_valid_graph_symbols_def[], *cfg_valid_boxes[];
extern const char *cfg_temp_scales[], *cfg_freq_modes[], *cfg_base_10_bitrate_values[];
extern const char *cfg_disable_preset_options[];
extern VecS cfg_current_boxes, cfg_preset_list, cfg_available_batteries;   /* kept strings */
extern int cfg_current_preset;            /* -1: none (std::optional) */
extern int cfg_write_new;
enum { ONE_DAY_MILLIS = 1000 * 60 * 60 * 24 };
char *cfg_get_config_dir(void);           /* kept string, or 0 */
int cfg_set_boxes(const char *boxes);
int cfg_validBoxSizes(const char *boxes);
int cfg_toggle_box(const char *box);
int cfg_presetsValid(const char *presets);
int cfg_apply_preset(const char *preset);
int cfg_locked(const char *name);
int cfg_getB(const char *name);
int cfg_getI(const char *name);
const char *cfg_getS(const char *name);
char *cfg_getAsString(const char *name);
int cfg_intValid(const char *name, const char *value);
int cfg_stringValid(const char *name, const char *value);
void cfg_setB(const char *name, int value);
void cfg_setI(const char *name, int value);
void cfg_setS(const char *name, const char *value);
int cfg_isbool_key(const char *name);
int cfg_isint_key(const char *name);
int cfg_isstr_key(const char *name);
void cfg_flip(const char *name);
void cfg_lock(void);
void cfg_unlock(void);
void cfg_load(const char *conf_file, VecS *load_warnings);
void cfg_write(void);
char *cfg_get_log_file(void);             /* kept string, or 0 */
char *cfg_current_config(void);           /* a temporary */
int cfg_ndescriptions(void);
const char *cfg_description(int i, int part);  /* descriptions[i][part] */

/* ---- what B0's units need from the boxes (btop_shared.hpp; the draw
   unit sets them) ---- */
extern int cpu_min_width, cpu_min_height, mem_min_width, mem_min_height;
extern int net_min_width, net_min_height, proc_min_width, proc_min_height;
extern int proc_shown, proc_selected_pid, proc_start, proc_selected, proc_selected_depth;
extern char *proc_selected_name;
#endif
