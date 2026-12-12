/* btop_log.c -- btop's src/btop_log.cpp in C.

   Copyright 2021 Aristocratos (jakob@qvantnet.com); the C translation
   2026, the c4-btop authors, changed from the original as NOTICE says.
   Licensed under the Apache License, Version 2.0 (the "License"); you may
   not use this file except in compliance with the License. You may obtain
   a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

   One thread, so no lock; no privileges to drop (btop's SUID guard). */
#include "btop.h"
#include <time.h>
#include <sys/stat.h>

const char *logger_log_levels[5] = { "DISABLED", "ERROR", "WARNING", "INFO", "DEBUG" };

static int level = LOG_ERROR;
static char *path;
static int header_done;

void logger_init(const char *p) { sset(&path, p); }
void logger_set_log_level(int l) { level = l; }

void logger_set_log_level_s(const char *l) {
	int i;
	for (i = 0; i < 5; i++) if (seq(logger_log_levels[i], l)) { level = i; return; }
}

int logger_enabled(int l) { return level >= l && path != 0; }

static int rotate_log_file(void) {
	struct stat st;
	if (stat(path, &st) == 0 && st.st_size > 1024 * 1024) {
		char *old = tcat(path, ".1", (char *)0);
		remove(old);
		if (rename(path, old) != 0) return 0;
	}
	return 1;
}

void logger_write(int l, const char *fmt, ...) {
	va_list ap;
	char *msg, stamp[32];
	time_t now;
	struct tm *t;
	FILE *f;
	if (!logger_enabled(l)) return;
	va_start(ap, fmt);
	msg = tvf(fmt, ap);
	va_end(ap);
	if (!rotate_log_file()) return;
	if (!(f = fopen(path, "a"))) return;
	if (!header_done) {
		header_done = 1;
		fprintf(f, "\n===> btop++ v%s\n", BTOP_VERSION);
	}
	now = time(0);
	t = gmtime(&now);
	if (t) strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", t);
	else stamp[0] = 0;
	fprintf(f, "%sZ | %s: %s\n", stamp, logger_log_levels[l], msg);
	fclose(f);
}

const char **logger_log_levels_list(void) {
	static const char *l[6] = { "DISABLED", "ERROR", "WARNING", "INFO", "DEBUG", 0 };
	return l;
}
