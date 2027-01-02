#pragma once
#include <stdio.h>
extern FILE *g_log;
void plog_open(const char *path);
void plog(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void plog_pump(void);
void plog_flush(void);
void plog_crash(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
