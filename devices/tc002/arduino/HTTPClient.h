// Arduino (ESP32) HTTPClient for the TC002 daemon: GET over WiFiClientSecure, the subset used by lib/bcp
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stdint.h>
#include "WString.h"
#include "WiFiClientSecure.h"

// Status codes as in the ESP32 HTTPClient
static const int HTTP_CODE_OK = 200;
static const int HTTP_CODE_NOT_FOUND = 404;
static const int HTTPC_ERROR_CONNECTION_REFUSED = -1;
static const int HTTPC_ERROR_SEND_HEADER_FAILED = -2;
static const int HTTPC_ERROR_NOT_CONNECTED = -4;
static const int HTTPC_ERROR_NO_HTTP_SERVER = -7;
static const int HTTPC_ERROR_READ_TIMEOUT = -11;

// Always speaks HTTP/1.0 with "Connection: close" (no chunked body): what lib/bcp asks for with useHTTP10(true).
// After GET() the stream is positioned at the start of the body.
class HTTPClient {
public:
    bool begin(WiFiClientSecure& client, const String& url);  // https://host[:port]/path only
    void addHeader(const String& name, const String& value);
    void useHTTP10(bool) {}
    int GET();
    Stream& getStream() { return *client_; }
    void end();

private:
    WiFiClientSecure* client_ = nullptr;
    String host_, path_, headers_;
    uint16_t port_ = 443;
};
