// Arduino Stream for the TC002 daemon: the reading part used by ArduinoJson (ARDUINOJSON_ENABLE_ARDUINO_STREAM)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>

class Stream {
public:
    virtual ~Stream() = default;
    virtual int read() = 0;                                   // next byte, -1 at the end, on error or timeout
    virtual size_t readBytes(char* buffer, size_t length) = 0;  // fewer than length at the end or on timeout
};
