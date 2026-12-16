#ifndef DUALLINK_DIAGLOG_H
#define DUALLINK_DIAGLOG_H
#include <stdio.h>
#include <stdarg.h>
static inline void diag_begin(const char *path) {
    FILE *f = fopen(path, "w");
    if (f) { fputs("DualLink 0.2.1 startup diagnostic\n", f); fclose(f); }
}
static inline void diag_log(const char *path, const char *fmt, ...) {
    FILE *f = fopen(path, "a");
    if (!f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
#endif
