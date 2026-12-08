// Arduino WiFiClientSecure for the TC002 daemon: TLS client over a TCP socket, mbedTLS
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>
#include <stdint.h>
#include "Stream.h"

// Without setInsecure() the server certificate must verify, but there are no trusted CAs (same as the TC001
// firmware, which always calls setInsecure()), so the handshake fails.
class WiFiClientSecure : public Stream {
public:
    WiFiClientSecure() = default;
    ~WiFiClientSecure() override { stop(); }
    WiFiClientSecure(const WiFiClientSecure&) = delete;
    WiFiClientSecure& operator=(const WiFiClientSecure&) = delete;

    void setInsecure() { insecure_ = true; }

    int connect(const char* host, uint16_t port);  // 1 = connected (TLS handshake done), 0 = failed
    bool connected() const { return tls_ != nullptr; }
    size_t write(const uint8_t* buffer, size_t size);
    int read() override;
    size_t readBytes(char* buffer, size_t length) override;
    void stop();

private:
    struct Tls;
    Tls* tls_ = nullptr;
    bool insecure_ = false;
};
