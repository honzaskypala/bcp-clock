// Arduino (ESP32) WebServer for the TC002 daemon: the subset used by lib/config, on a non-blocking socket
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <functional>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include "WString.h"
#include "WiFi.h"

enum HTTPMethod { HTTP_ANY, HTTP_GET, HTTP_POST, HTTP_DELETE };

// One request per handleClient() call, HTTP/1.1 answered with "Connection: close"; arguments from the query
// string and from an application/x-www-form-urlencoded body.
// Port 80 belongs to the display firmware on the TC002: a server created for port 80 listens on port80Replacement
// (default 8080) instead.
class WebServer {
public:
    typedef std::function<void(void)> Handler;
    static uint16_t port80Replacement;

    explicit WebServer(int port = 80);
    ~WebServer();
    WebServer(const WebServer&) = delete;
    WebServer& operator=(const WebServer&) = delete;

    void on(const String& path, HTTPMethod method, Handler handler);
    void onNotFound(Handler handler) { notFound_ = handler; }
    void begin();
    void stop();
    void handleClient();

    bool hasArg(const String& name) const;
    String arg(const String& name) const;
    void collectHeaders(const char* [], size_t) {}  // every request header is kept
    String header(const String& name) const;          // of the current request, empty if missing
    void sendHeader(const String& name, const String& value) { headers_ += name + ": " + value + "\r\n"; }
    void send(int code, const char* contentType = nullptr, const String& content = String());
    void send(int code, const String& contentType, const String& content) { send(code, contentType.c_str(), content); }

    uint16_t port() const { return port_; }

private:
    struct Route {
        String path;
        HTTPMethod method;
        Handler handler;
    };
    uint16_t port_;
    int listenFd_ = -1;
    std::vector<Route> routes_;
    Handler notFound_;

    // current request
    int clientFd_ = -1;
    std::vector<std::pair<String, String>> args_;
    std::string requestHead_;  // request line and headers
    String headers_;
    bool responded_ = false;

    static const int REQUEST_FAILED = -1;
    int readRequest(String& method, String& path);   // 0 = read, REQUEST_FAILED, or 413 = too large
};
