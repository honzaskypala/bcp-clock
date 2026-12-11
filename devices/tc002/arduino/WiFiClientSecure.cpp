// Arduino WiFiClientSecure for the TC002 daemon: TLS client over a TCP socket, mbedTLS
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "WiFiClientSecure.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

static const int TIMEOUT_MS = 5000;  // connect, handshake and each read, as the ESP32 HTTPClient default

struct WiFiClientSecure::Tls {
    mbedtls_net_context net;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_x509_crt rootCas;
    bool eof = false;

    Tls() {
        mbedtls_net_init(&net);
        mbedtls_ssl_init(&ssl);
        mbedtls_ssl_config_init(&conf);
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&drbg);
        mbedtls_x509_crt_init(&rootCas);
    }
    ~Tls() {
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&conf);
        mbedtls_x509_crt_free(&rootCas);
        mbedtls_ctr_drbg_free(&drbg);
        mbedtls_entropy_free(&entropy);
        mbedtls_net_free(&net);
    }
};

// ---- TCP ----

// Blocking socket connected within TIMEOUT_MS, -1 on failure
static int connectTcp(const char* host, uint16_t port) {
    char portText[6];
    snprintf(portText, sizeof(portText), "%u", port);
    struct addrinfo hints = {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* addrs = nullptr;
    if (getaddrinfo(host, portText, &hints, &addrs) != 0) return -1;

    int fd = -1;
    for (struct addrinfo* a = addrs; a && fd < 0; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        int flags = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        int rc = connect(fd, a->ai_addr, a->ai_addrlen);
        if (rc != 0 && errno == EINPROGRESS) {
            struct pollfd p = {fd, POLLOUT, 0};
            int err = 0;
            socklen_t len = sizeof(err);
            if (poll(&p, 1, TIMEOUT_MS) == 1 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) == 0 && err == 0) {
                rc = 0;
            }
        }
        if (rc != 0) {
            close(fd);
            fd = -1;
            continue;
        }
        fcntl(fd, F_SETFL, flags);
        struct timeval tv = {TIMEOUT_MS / 1000, 0};
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    }
    freeaddrinfo(addrs);
    return fd;
}

// ---- Connection ----

int WiFiClientSecure::connect(const char* host, uint16_t port) {
    stop();
    if (psa_crypto_init() != PSA_SUCCESS) return 0;  // TLS 1.3 in mbedTLS 3.x needs PSA crypto

    Tls* t = new Tls();
    t->net.fd = connectTcp(host, port);
    bool ok = t->net.fd >= 0 &&
        mbedtls_ctr_drbg_seed(&t->drbg, mbedtls_entropy_func, &t->entropy, nullptr, 0) == 0 &&
        mbedtls_ssl_config_defaults(&t->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT) == 0;
    if (ok && !insecure_ && rootCaPem_) {
        // PEM parsing needs the terminating null counted in the length; < 0 = no certificate parsed at all
        ok = mbedtls_x509_crt_parse(&t->rootCas, reinterpret_cast<const unsigned char*>(rootCaPem_),
                                    strlen(rootCaPem_) + 1) >= 0;
        if (ok) mbedtls_ssl_conf_ca_chain(&t->conf, &t->rootCas, nullptr);
    }
    if (ok) {
        mbedtls_ssl_conf_authmode(&t->conf, insecure_ ? MBEDTLS_SSL_VERIFY_NONE : MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_rng(&t->conf, mbedtls_ctr_drbg_random, &t->drbg);
        mbedtls_ssl_conf_read_timeout(&t->conf, TIMEOUT_MS);
        ok = mbedtls_ssl_setup(&t->ssl, &t->conf) == 0 && mbedtls_ssl_set_hostname(&t->ssl, host) == 0;
    }
    if (ok) {
        mbedtls_ssl_set_bio(&t->ssl, &t->net, mbedtls_net_send, nullptr, mbedtls_net_recv_timeout);
        int rc;
        do {
            rc = mbedtls_ssl_handshake(&t->ssl);
        } while (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE);
        ok = rc == 0;
    }
    if (!ok) {
        delete t;
        return 0;
    }
    tls_ = t;
    return 1;
}

void WiFiClientSecure::stop() {
    if (!tls_) return;
    mbedtls_ssl_close_notify(&tls_->ssl);
    delete tls_;
    tls_ = nullptr;
}

// ---- Data ----

size_t WiFiClientSecure::write(const uint8_t* buffer, size_t size) {
    if (!tls_) return 0;
    size_t done = 0;
    while (done < size) {
        int rc = mbedtls_ssl_write(&tls_->ssl, buffer + done, size - done);
        if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
        if (rc <= 0) break;
        done += rc;
    }
    return done;
}

size_t WiFiClientSecure::readBytes(char* buffer, size_t length) {
    if (!tls_) return 0;
    size_t done = 0;
    while (done < length && !tls_->eof) {
        int rc = mbedtls_ssl_read(&tls_->ssl, reinterpret_cast<unsigned char*>(buffer) + done, length - done);
        if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE ||
            rc == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) {
            continue;  // a TLS 1.3 session ticket arrives after the handshake: read on
        }
        if (rc <= 0) {  // 0 / close notify = end of the response, other errors and timeout end it too
            tls_->eof = true;
            break;
        }
        done += rc;
    }
    return done;
}

int WiFiClientSecure::read() {
    char c;
    return readBytes(&c, 1) == 1 ? static_cast<unsigned char>(c) : -1;
}
