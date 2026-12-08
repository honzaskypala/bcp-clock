// Arduino Print and Printable for the TC002 daemon: the subset used by ArduinoJson
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>
#include <stdint.h>

class Print {
public:
    virtual ~Print() = default;
    virtual size_t write(uint8_t c) = 0;
    virtual size_t write(const uint8_t* buffer, size_t size) {
        size_t n = 0;
        while (n < size && write(buffer[n])) n++;
        return n;
    }
};

class Printable {
public:
    virtual ~Printable() = default;
    virtual size_t printTo(Print& p) const = 0;
};
