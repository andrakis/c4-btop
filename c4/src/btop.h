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
int theme_has_gradient(const char *name);  /* gradients.contains(name) */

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
void cfg_force_int(const char *name, int value);   /* Config::ints.at(name) = value, past the lock */
void cfg_lock(void);
void cfg_unlock(void);
void cfg_load(const char *conf_file, VecS *load_warnings);
void cfg_write(void);
char *cfg_get_log_file(void);             /* kept string, or 0 */
char *cfg_current_config(void);           /* a temporary */
int cfg_ndescriptions(void);
const char *cfg_description(int i, int part);  /* descriptions[i][part] */

/* ---- the boxes' sizes and state (btop_shared.hpp; btop_draw.c's) ---- */
extern int cpu_min_width, cpu_min_height, mem_min_width, mem_min_height;
extern int net_min_width, net_min_height, proc_min_width, proc_min_height;
extern int proc_shown, proc_selected_pid, proc_start, proc_selected, proc_selected_depth;
extern char *proc_selected_name;

/* ---- Runner, Shared, Menu, Input: what drawing reads (btop.c,
   the collector, btop_menu.c, btop_input.c) ---- */
extern int runner_stopping, runner_redraw, runner_pause_output, runner_active, runner_coreNum_reset;
extern long shared_coreCount, shared_page_size, shared_clk_tck;
extern int menu_active, menu_redraw;
typedef struct { int line, col, height, width; } Mouse_loc;
extern Map input_mouse_mappings;          /* name -> Mouse_loc* (kept) */
void mouse_map(const char *name, int line, int col, int height, int width);
void mouse_unmap(const char *name);

/* ---- Symbols (btop_draw.hpp) ---- */
extern const char *Symbols_h_line, *Symbols_v_line, *Symbols_dotted_v_line, *Symbols_left_up;
extern const char *Symbols_right_up, *Symbols_left_down, *Symbols_right_down;
extern const char *Symbols_round_left_up, *Symbols_round_right_up, *Symbols_round_left_down, *Symbols_round_right_down;
extern const char *Symbols_title_left_down, *Symbols_title_right_down, *Symbols_title_left, *Symbols_title_right;
extern const char *Symbols_div_right, *Symbols_div_left, *Symbols_div_up, *Symbols_div_down;
extern const char *Symbols_up, *Symbols_down, *Symbols_left, *Symbols_right, *Symbols_enter;
extern const char *Symbols_meter, *Symbols_superscript[10];
const char **graph_symbols(const char *name);  /* graph_symbols.at(name): 25 */

/* ---- Draw ---- */
char *draw_banner_gen(int y, int x, int centered, int redraw);
typedef struct { int pos, upos, numeric; char *text; } TextEdit;   /* text kept */
void textedit_init(TextEdit *t, const char *text, int numeric);
int textedit_command(TextEdit *t, const char *key);
char *textedit_str(TextEdit *t, int limit);
void textedit_clear(TextEdit *t);
char *draw_createBox(int x, int y, int width, int height, const char *line_color, int fill,
	const char *title, const char *title2, int num);
int draw_update_clock(int force);

typedef struct { int width; char *color_gradient; int invert; char *cache[101]; } Meter;
void meter_init(Meter *m, int width, const char *color_gradient, int invert);
void meter_free(Meter *m);
const char *meter_str(Meter *m, int value);

typedef VEC(Buf) VecBuf;
typedef struct {
	int width, height;
	char *color_gradient;
	Buf out;
	char *symbol;
	int invert, no_zero;
	i64 offset, last, max_value;
	int current, tty_mode;
	VecBuf graphs[2];
} Graph;
void graph_init(Graph *g, int width, int height, const char *color_gradient, VecLL *data,
	const char *symbol, int invert, int no_zero, i64 max_value, i64 offset);
void graph_free(Graph *g);
const char *graph_update(Graph *g, VecLL *data, int data_same);   /* operator()(data, data_same) */
const char *graph_str(Graph *g);                                  /* operator()() */
void draw_calcSizes(void);

/* ---- what the collectors give (btop_shared.hpp) ---- */
enum { CPU_NFIELDS = 11 };
extern const char *cpu_field_names[CPU_NFIELDS];
typedef VEC(VecLL) VecVLL;
typedef struct {
	VecLL cpu_percent[CPU_NFIELDS];           /* total, user, nice, system, idle, ... guest_nice */
	VecVLL core_percent;
	VecVLL temp;
	i64 temp_max;
	double load_avg[3];
	float usage_watts;
	int has_active_cpus;
	VecI active_cpus;
} cpu_info;
VecLL *cpu_percent_of(cpu_info *c, const char *field);   /* safeVal(cpu.cpu_percent, field) */

extern char *cpu_box, *cpu_cpuName, *cpu_cpuHz, *cpu_container_engine;   /* container_engine: 0 none */
extern int cpu_x, cpu_y, cpu_width, cpu_height;
extern int cpu_shown, cpu_redraw, cpu_got_sensors, cpu_cpu_temp_only, cpu_has_battery, cpu_supports_watts;
extern VecS cpu_available_fields, cpu_available_sensors;
extern int cpu_bat_percent; extern float cpu_bat_watts; extern long cpu_bat_seconds; extern char *cpu_bat_status;
char *cpu_get_cpuHz(void);                /* the collector's */
char *cpu_trim_name(const char *name);    /* btop_shared.c */
char *cpu_draw(cpu_info *cpu, int force_redraw, int data_same);

enum { MEM_USED, MEM_AVAILABLE, MEM_CACHED, MEM_FREE, MEM_SWAP_TOTAL, MEM_SWAP_USED, MEM_SWAP_FREE, MEM_NSTATS };
extern const char *mem_stat_names[MEM_NSTATS];
int mem_stat_index(const char *name);
typedef struct {
	char *dev, *name, *fstype, *stat;         /* kept */
	i64 total, used, free;
	int used_percent, free_percent;
	i64 old_io[3];
	VecLL io_read, io_write, io_activity;
} disk_info;
typedef struct {
	u64 stats[MEM_NSTATS];
	VecLL percent[MEM_NSTATS];
	Map disks;                                /* name -> disk_info* */
	VecS disks_order;                         /* kept */
} mem_info;
extern char *mem_box;
extern int mem_x, mem_y, mem_width, mem_height, mem_has_swap, mem_shown, mem_redraw, mem_disk_ios;
u64 mem_get_totalMem(void);               /* the collector's */
char *mem_draw(mem_info *mem, int force_redraw, int data_same);
disk_info *disk_new(void);
void disk_free(void *d);

typedef struct { u64 speed, top, total, last, offset, rollover; } net_stat;
typedef struct {
	VecLL bandwidth[2];                       /* download, upload */
	net_stat stat[2];
	char *ipv4, *ipv6;                        /* kept */
	int connected;
} net_info;
int net_dir_index(const char *dir);       /* "download" 0, "upload" 1 */
extern char *net_box, *net_selected_iface;
extern int net_x, net_y, net_width, net_height, net_shown, net_redraw, net_rescale;
extern VecS net_interfaces;
extern u64 net_graph_max[2];
char *net_draw(net_info *net, int force_redraw, int data_same);

typedef struct {
	i64 pid;
	char *name, *cmd, *short_cmd;             /* kept */
	i64 threads;
	int name_offset;
	char *user;
	u64 mem;
	double cpu_p, cpu_c;
	char state;
	i64 p_nice;
	u64 ppid, cpu_s, cpu_t, death_time;
	char *prefix;
	i64 depth, tree_index;
	int collapsed, filtered;
} proc_info;
typedef VEC(proc_info) VecProc;
void proc_info_init(proc_info *p, i64 pid);
void proc_info_free(proc_info *p);
void proc_info_copy(proc_info *dst, const proc_info *src);   /* deep */
typedef struct {
	i64 last_pid;
	int skip_smaps;
	proc_info entry;
	char *elapsed, *parent, *status, *io_read, *io_write, *memory;   /* kept */
	i64 first_mem;
	VecLL cpu_percent, mem_bytes;
} detail_container;
extern detail_container proc_detailed;
void detail_reset(detail_container *d);
extern char *proc_box;
extern int proc_x, proc_y, proc_width, proc_height, proc_redraw, proc_select_max;
extern int proc_numpids, proc_detailed_pid;
extern int proc_collapse, proc_expand, proc_filter_found, proc_toggle_children, proc_collapse_all;
extern int proc_scroll_pos, proc_resized;
extern TextEdit proc_filter;
extern const char *proc_sort_vector[];    /* 8, then 0 */
const char *proc_state_name(int state);   /* proc_states, or 0 */
int proc_selection(const char *cmd_key);
char *proc_draw(VecProc *plist, int force_redraw, int data_same);
void proc_clear_graphs(void);             /* p_counters and p_graphs .clear() */

/* btop_shared.c: sorting, filtering and the tree, as each btop collector does them */
typedef struct tree_proc { proc_info *entry; VEC(struct tree_proc) children; } tree_proc;
typedef VEC(tree_proc) VecTree;
void proc_sorter(VecProc *v, const char *sorting, int reverse, int tree);
void proc_tree_sort(VecTree *v, const char *sorting, int reverse, int paused, int *c_index, int index_max, int collapsed);
int proc_matches_filter(const proc_info *p, const char *filter);
void proc_tree_gen(proc_info *cur, VecProc *in, VecTree *out, int cur_depth, int collapsed,
	const char *filter, int found, int no_update, int should_filter);
void proc_collect_prefixes(tree_proc *t, int is_last, const char *header);
void proc_toggle_tree_collapse(VecProc *v);
void proc_auto_collapse_oversized(VecProc *v, int tree_mode_change);
void tree_free(VecTree *v);
typedef struct { int should_filter, sorted_change, tree_mode_change; } ProcCollect;
void proc_collect_begin(ProcCollect *pc);
/* found: the pids seen this update (parents not in it become 0 in tree
   view), or 0 to keep every parent */
void proc_collect_finish(VecProc *current_procs, ProcCollect *pc, int no_update, VecLL *found);
void stable_sort_(void *base, int n, int size, int (*cmp)(const void *, const void *));

/* ---- Input (btop_input.c) ---- */
extern int input_polling, input_mouse_pos[2];
int input_poll(u64 timeout);              /* (u64)-1: wait for ever */
char *input_get(void);
char *input_wait(void);
void input_interrupt(void);
void input_clear(void);
void input_process(const char *key);

/* ---- Menu (btop_menu.c) ---- */
enum { MENU_SIZEERROR, MENU_SIGNALCHOOSE, MENU_SIGNALSEND, MENU_SIGNALRETURN, MENU_OPTIONS, MENU_HELP, MENU_RENICE, MENU_MAIN };
extern Map menu_mouse_mappings;
extern int menu_signalToSend;
void menu_process(const char *key);
void menu_show(int menu, int signal);
const char **logger_log_levels_list(void);   /* btop_log.c: the levels, 0-ended */

/* ---- Runner (btop.c) ---- */
void runner_run(const char *box, int no_update, int force_redraw);
void tr(const char *what);                 /* BTOP_TRACE=1: a line on stderr */

/* ---- what a collector gives (btop_collect_*.c; btop has one per OS) ---- */
void shared_init(void);
cpu_info *cpu_collect(int no_update);
mem_info *mem_collect(int no_update);
net_info *net_collect(int no_update);
VecProc *proc_collect(int no_update);
net_info *net_current(const char *iface);  /* Net::current_net.at(iface), or 0 */
void cpu_update_core_mapping(void);        /* Cpu::core_mapping = get_core_mapping() */
int proc_set_priority(int pid, int priority);

/* ---- vmtop (btop_collect_hv.c): btop in VM 0 of c4pc's hypervisor, the
   whole c4pc in its boxes and a machines box; vm_mode 0 is plain btop ---- */
extern int vm_mode;
extern char *vm_box;
extern int vm_x, vm_y, vm_width, vm_height, vm_shown, vm_redraw, vm_nrows;   /* btop_draw.c's */
int vm_init(void);                         /* 1: it can run here */
void vm_collect(int no_update);            /* the hypervisor's answers for this update */
char *vm_draw(int force_redraw, int data_same);
int vm_rows(void);                         /* machines made */
int vm_chosen(void);                       /* whose tasks the proc box shows: 0 VM 0 */
void vm_choose(int step);
int vm_take_changed(void);
char *vm_tasks_label(void);
int hv_ncpu(void);
u64 hv_now_ms(void);
char *hv_cpu_name(void);
char *hv_cpu_hz(void);
cpu_info *hv_cpu_collect(int no_update);
void hv_mem_numbers(i64 *total, i64 *held, i64 *used, i64 *swap, i64 *swapused);
void hv_net_list(VecS *names);
int hv_net_vals(const char *iface, u64 *vals, const char **ip, int *connected);
VecProc *hv_proc_collect(int no_update);
void hv_proc_reset(void);
#endif
