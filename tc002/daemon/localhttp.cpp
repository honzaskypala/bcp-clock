// Plain HTTP/1.1 requests to the display firmware of the TC002 (stock or AWTRIX NG), on the clock or over WiFi
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "localhttp.h"

#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

static const int TIMEOUT_S = 3;

static int connectTo(const std::string& host, uint16_t port) {
    char portText[6];
    snprintf(portText, sizeof(portText), "%u", port);
    struct addrinfo hints = {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* addrs = nullptr;
    if (getaddrinfo(host.c_str(), portText, &hints, &addrs) != 0) return -1;
    int fd = -1;
    for (struct addrinfo* a = addrs; a && fd < 0; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        struct timeval tv = {TIMEOUT_S, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        if (connect(fd, a->ai_addr, a->ai_addrlen) != 0) {  // local network: the send timeout bounds it
            close(fd);
            fd = -1;
        }
    }
    freeaddrinfo(addrs);
    return fd;
}

static bool sendAll(int fd, const std::string& data) {
    size_t done = 0;
    while (done < data.size()) {
        ssize_t n = send(fd, data.data() + done, data.size() - done, 0);
        if (n <= 0) return false;
        done += n;
    }
    return true;
}

int httpRequest(const std::string& host, uint16_t port, const char* method, const std::string& path,
                const std::string& requestBody, std::string* body) {
    int fd = connectTo(host, port);
    if (fd < 0) return -1;

    std::string request = std::string(method) + " " + path + " HTTP/1.1\r\nHost: " + host +
                          "\r\nConnection: close\r\n";
    if (!requestBody.empty() || strcmp(method, "GET") != 0) {
        request += "Content-Type: application/json\r\nContent-Length: " + std::to_string(requestBody.size()) + "\r\n";
    }
    request += "\r\n" + requestBody;

    std::string response;
    if (sendAll(fd, request)) {
        char buffer[2048];
        ssize_t n;
        while ((n = recv(fd, buffer, sizeof(buffer), 0)) > 0) response.append(buffer, n);
    }
    close(fd);

    int status = -1;
    if (sscanf(response.c_str(), "HTTP/1.%*d %d", &status) != 1) return -1;
    if (body) {
        size_t headerEnd = response.find("\r\n\r\n");
        *body = headerEnd == std::string::npos ? std::string() : response.substr(headerEnd + 4);
    }
    return status;
}
