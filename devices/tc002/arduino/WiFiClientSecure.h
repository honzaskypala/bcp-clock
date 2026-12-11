// Arduino WiFiClientSecure for the TC002 daemon: TLS client over a TCP socket, mbedTLS
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>
#include <stdint.h>
#include "Stream.h"

// The server certificate must chain to a root CA given by setCACert() (concatenated PEM, kept by pointer as on the
// ESP32), unless setInsecure() turns verification off. Without either the handshake fails.
class WiFiClientSecure : public Stream {
public:
    WiFiClientSecure() = default;
    ~WiFiClientSecure() override { stop(); }
    WiFiClientSecure(const WiFiClientSecure&) = delete;
    WiFiClientSecure& operator=(const WiFiClientSecure&) = delete;

    void setInsecure() { insecure_ = true; }
    void setCACert(const char* rootCaPem) { rootCaPem_ = rootCaPem; }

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
    const char* rootCaPem_ = nullptr;
};
