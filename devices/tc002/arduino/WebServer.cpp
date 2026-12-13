// Arduino (ESP32) WebServer for the TC002 daemon: the subset used by lib/config, on a non-blocking socket
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "WebServer.h"

#include <algorithm>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

uint16_t WebServer::port80Replacement = 8080;

static const size_t MAX_REQUEST_BYTES = 16384;
static const int CLIENT_TIMEOUT_S = 2;            // one send or one wait for data
static const long REQUEST_TIMEOUT_MS = 3000;      // the whole request: a client sending slowly must not hold up the loop

static long elapsedMs(const struct timespec& since) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - since.tv_sec) * 1000 + (now.tv_nsec - since.tv_nsec) / 1000000;
}

WebServer::WebServer(int port) : port_(port == 80 ? port80Replacement : static_cast<uint16_t>(port)) {}

WebServer::~WebServer() {
    stop();
}

void WebServer::on(const String& path, HTTPMethod method, Handler handler) {
    routes_.push_back({path, method, handler});
}

void WebServer::begin() {
    stop();
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return;
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port_);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0 || listen(fd, 4) != 0) {
        fprintf(stderr, "WebServer: cannot listen on port %u: %s\n", port_, strerror(errno));
        close(fd);
        return;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    listenFd_ = fd;
}

void WebServer::stop() {
    if (listenFd_ >= 0) close(listenFd_);
    listenFd_ = -1;
}

// ---- Request ----

static int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static String decodeUrl(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < s.size() && hexValue(s[i + 1]) >= 0 && hexValue(s[i + 2]) >= 0) {
            out += static_cast<char>(hexValue(s[i + 1]) * 16 + hexValue(s[i + 2]));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return String(out);
}

static void parseArgs(const std::string& text, std::vector<std::pair<String, String>>& args) {
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('&', start);
        if (end == std::string::npos) end = text.size();
        std::string pair = text.substr(start, end - start);
        if (!pair.empty()) {
            size_t eq = pair.find('=');
            args.push_back({decodeUrl(pair.substr(0, eq)), eq == std::string::npos ? String() : decodeUrl(pair.substr(eq + 1))});
        }
        start = end + 1;
    }
}

// 0 = request read, REQUEST_FAILED = nothing usable (error, timeout), 413 = larger than MAX_REQUEST_BYTES
int WebServer::readRequest(String& method, String& path) {
    std::string data;
    size_t headerEnd = std::string::npos, contentLength = 0;
    char buffer[2048];
    struct timespec started;
    clock_gettime(CLOCK_MONOTONIC, &started);
    for (;;) {
        if (headerEnd != std::string::npos) {
            if (headerEnd + 4 + contentLength > MAX_REQUEST_BYTES) return 413;
            if (data.size() >= headerEnd + 4 + contentLength) break;
        }
        if (data.size() >= MAX_REQUEST_BYTES) break;
        long left = REQUEST_TIMEOUT_MS - elapsedMs(started);
        struct pollfd p = {clientFd_, POLLIN, 0};
        if (left <= 0 || poll(&p, 1, static_cast<int>(left)) != 1) return REQUEST_FAILED;
        ssize_t n = recv(clientFd_, buffer, sizeof(buffer), 0);
        if (n <= 0) return REQUEST_FAILED;
        data.append(buffer, n);
        if (headerEnd == std::string::npos && (headerEnd = data.find("\r\n\r\n")) != std::string::npos) {
            std::string head = data.substr(0, headerEnd);
            for (char& c : head) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            size_t cl = head.find("\r\ncontent-length:");
            if (cl != std::string::npos) contentLength = strtoul(head.c_str() + cl + 17, nullptr, 10);
        }
    }
    if (headerEnd == std::string::npos) return REQUEST_FAILED;
    requestHead_ = data.substr(0, headerEnd + 2);  // every line ends with \r\n

    // "METHOD /path?query HTTP/1.x"
    std::string line = data.substr(0, data.find("\r\n"));
    size_t sp1 = line.find(' '), sp2 = line.rfind(' ');
    if (sp1 == std::string::npos || sp2 <= sp1) return REQUEST_FAILED;
    method = String(line.substr(0, sp1));
    std::string target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    size_t q = target.find('?');
    path = String(target.substr(0, q));
    if (q != std::string::npos) parseArgs(target.substr(q + 1), args_);
    parseArgs(data.substr(headerEnd + 4, contentLength), args_);  // form body
    return 0;
}

void WebServer::handleClient() {
    if (listenFd_ < 0) return;
    clientFd_ = accept(listenFd_, nullptr, nullptr);
    if (clientFd_ < 0) return;  // no pending connection
    fcntl(clientFd_, F_SETFL, fcntl(clientFd_, F_GETFL, 0) & ~O_NONBLOCK);
    struct timeval tv = {CLIENT_TIMEOUT_S, 0};
    setsockopt(clientFd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(clientFd_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    args_.clear();
    headers_ = "";
    responded_ = false;
    String method, path;
    int read = readRequest(method, path);
    if (read == 413) {
        send(413, "text/plain", "Request too large");
    } else if (read == 0) {
        HTTPMethod m = method == "GET" ? HTTP_GET : method == "POST" ? HTTP_POST
                     : method == "DELETE" ? HTTP_DELETE : HTTP_ANY;
        bool handled = false;
        for (const Route& r : routes_) {
            if (r.path == path && (r.method == HTTP_ANY || r.method == m)) {
                r.handler();
                handled = true;
                break;
            }
        }
        if (!handled && notFound_) notFound_();
        if (!responded_) send(500, "text/plain", "No response");
    }
    close(clientFd_);
    clientFd_ = -1;
}

// ---- Arguments ----

bool WebServer::hasArg(const String& name) const {
    for (const auto& a : args_) {
        if (a.first == name) return true;
    }
    return false;
}

String WebServer::arg(const String& name) const {
    for (const auto& a : args_) {
        if (a.first == name) return a.second;
    }
    return String();
}

// Header names are case insensitive
String WebServer::header(const String& name) const {
    const std::string wanted = std::string("\r\n") + name.c_str() + ":";
    const auto same = [](char a, char b) {
        return tolower(static_cast<unsigned char>(a)) == tolower(static_cast<unsigned char>(b));
    };
    auto found = std::search(requestHead_.begin(), requestHead_.end(), wanted.begin(), wanted.end(), same);
    if (found == requestHead_.end()) return String();
    size_t start = (found - requestHead_.begin()) + wanted.size();
    start = requestHead_.find_first_not_of(" \t", start);
    String value(requestHead_.substr(start, requestHead_.find("\r\n", start) - start));
    value.trim();
    return value;
}

// ---- Response ----

static const char* reasonPhrase(int code) {
    switch (code) {
        case 200: return "OK";
        case 204: return "No Content";
        case 302: return "Found";
        case 303: return "See Other";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 413: return "Payload Too Large";
        default:  return code >= 500 ? "Internal Server Error" : "Status";
    }
}

void WebServer::send(int code, const char* contentType, const String& content) {
    if (clientFd_ < 0 || responded_) return;
    responded_ = true;
    String response = "HTTP/1.1 " + String(code) + " " + reasonPhrase(code) + "\r\n" + headers_;
    if (contentType && *contentType) response += String("Content-Type: ") + contentType + "\r\n";
    response += "Content-Length: " + String(content.length()) + "\r\nConnection: close\r\n\r\n";
    response += content;
    size_t done = 0;
    while (done < response.length()) {
        ssize_t n = ::send(clientFd_, response.c_str() + done, response.length() - done, 0);
        if (n <= 0) break;
        done += n;
    }
}
