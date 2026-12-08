// Minimal Arduino API for the TC002 daemon (Linux): types, String, millis()
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "WString.h"

// Milliseconds since an arbitrary start, monotonic (wraps like on Arduino)
inline unsigned long millis() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<unsigned long>(ts.tv_sec) * 1000UL + static_cast<unsigned long>(ts.tv_nsec / 1000000L);
}
