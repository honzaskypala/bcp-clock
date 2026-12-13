// Minimal Arduino API for the TC002 daemon (Linux): types, String, Print, Stream, Serial, millis()
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "Print.h"
#include "Stream.h"
#include "WString.h"
#include "freertos.h"

// ESP32 RTC memory attribute: plain memory on Linux (a restart of the daemon clears it)
#define RTC_NOINIT_ATTR

// Program memory is plain memory. pgm_read_dword reads an unsigned long, as Adafruit_GFX's own fallback,
// because pgm_read_pointer (identical to Adafruit_GFX's) uses it for pointers, 64-bit on the host.
#define PROGMEM
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#define pgm_read_word(addr) (*(const unsigned short *)(addr))
#define pgm_read_dword(addr) (*(const unsigned long *)(addr))
#define pgm_read_pointer(addr) ((void *)pgm_read_dword(addr))
class __FlashStringHelper;  // F("...") strings: only declared, nothing uses them

// ESP32 core helpers
#define _min(a, b) ((a) < (b) ? (a) : (b))
#define _max(a, b) ((a) > (b) ? (a) : (b))
inline uint32_t esp_random() {
    uint32_t value = 0;
    FILE* urandom = fopen("/dev/urandom", "rb");
    if (!urandom || fread(&value, sizeof(value), 1, urandom) != 1) abort();  // never a guessable value
    fclose(urandom);
    return value;
}

// Milliseconds since an arbitrary start, monotonic (wraps like on Arduino)
inline unsigned long millis() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<unsigned long>(ts.tv_sec) * 1000UL + static_cast<unsigned long>(ts.tv_nsec / 1000000L);
}

// Serial console: standard output
class HardwareSerial : public Print {
public:
    size_t write(uint8_t c) override;
    size_t write(const uint8_t* buffer, size_t size) override;
    explicit operator bool() const { return true; }
};
extern HardwareSerial Serial;
