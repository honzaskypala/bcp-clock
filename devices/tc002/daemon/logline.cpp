// Log of the TC002 daemon: lines with the UTC time on standard output
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "logline.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

void logLine(const char* fmt, ...) {
    char line[512];
    time_t now = time(nullptr);
    struct tm t;
    size_t len = strftime(line, sizeof(line), "%Y-%m-%d %H:%M:%S ", gmtime_r(&now, &t));
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(line + len, sizeof(line) - len - 1, fmt, args);  // room for the newline kept
    va_end(args);
    if (n > 0) len += (size_t)n < sizeof(line) - len - 1 ? (size_t)n : sizeof(line) - len - 2;
    line[len] = '\n';
    line[len + 1] = '\0';
    fputs(line, stdout);
}
