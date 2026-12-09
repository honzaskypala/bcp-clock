// Log of the TC002 daemon: lines with the UTC time on standard output
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

// One log line (printf format), written at once so lines of two threads do not mix
void logLine(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
