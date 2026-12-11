// Arduino Print and Printable for the TC002 daemon: the subset used by ArduinoJson, Adafruit_GFX and the modes
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "WString.h"

class Print {
public:
    virtual ~Print() = default;
    virtual size_t write(uint8_t c) = 0;
    // Writes every byte, as the ESP32 core: a sink returns 0 for a byte it only stores (UTF8canvas16 inside a
    // UTF-8 sequence), stopping there would cut the text at its first non-ASCII character
    virtual size_t write(const uint8_t* buffer, size_t size) {
        size_t n = 0;
        for (size_t i = 0; i < size; i++) n += write(buffer[i]);
        return n;
    }
    size_t write(const char* s) { return s ? write(reinterpret_cast<const uint8_t*>(s), strlen(s)) : 0; }
    size_t print(const char* s) { return write(s); }
    size_t print(const String& s) { return write(reinterpret_cast<const uint8_t*>(s.c_str()), s.length()); }
    size_t print(char c) { return write(static_cast<uint8_t>(c)); }
    size_t println() { return write("\n"); }
    size_t println(const char* s) { return print(s) + println(); }
    size_t println(const String& s) { return print(s) + println(); }
    // As the ESP32 core: formatted into a buffer, longer output is cut
    size_t printf(const char* format, ...) __attribute__((format(printf, 2, 3))) {
        char buffer[256];
        va_list args;
        va_start(args, format);
        int n = vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        return n < 0 ? 0 : write(buffer);
    }
};

class Printable {
public:
    virtual ~Printable() = default;
    virtual size_t printTo(Print& p) const = 0;
};
