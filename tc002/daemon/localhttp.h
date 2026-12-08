// Plain HTTP/1.1 requests to the display firmware of the TC002 (stock or AWTRIX NG), on the clock or over WiFi
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stdint.h>
#include <string>

// Sends one request with "Connection: close" and reads the whole response.
// Returns the HTTP status, -1 on a connection or protocol error; the body goes to *body when given, as received
// (a chunked body is not decoded).
int httpRequest(const std::string& host, uint16_t port, const char* method, const std::string& path,
                const std::string& requestBody, std::string* body = nullptr);
