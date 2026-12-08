// Arduino (ESP32) HTTPClient for the TC002 daemon: GET over WiFiClientSecure, the subset used by lib/bcp
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "HTTPClient.h"
#include <stdlib.h>

static const unsigned int MAX_HEADER_BYTES = 16384;

bool HTTPClient::begin(WiFiClientSecure& client, const String& url) {
    const String scheme = "https://";
    if (!url.startsWith(scheme)) return false;
    String rest = url.substring(scheme.length());
    int slash = rest.indexOf('/');
    String hostPort = slash < 0 ? rest : rest.substring(0, slash);
    path_ = slash < 0 ? String("/") : rest.substring(slash);
    int colon = hostPort.indexOf(':');
    host_ = colon < 0 ? hostPort : hostPort.substring(0, colon);
    port_ = colon < 0 ? 443 : static_cast<uint16_t>(hostPort.substring(colon + 1).toInt());
    if (host_.isEmpty() || port_ == 0) return false;
    client_ = &client;
    headers_ = "";
    return true;
}

void HTTPClient::addHeader(const String& name, const String& value) {
    headers_ += name + ": " + value + "\r\n";
}

int HTTPClient::GET() {
    if (!client_) return HTTPC_ERROR_NOT_CONNECTED;
    if (!client_->connect(host_.c_str(), port_)) return HTTPC_ERROR_CONNECTION_REFUSED;

    String request = "GET " + path_ + " HTTP/1.0\r\nHost: " + host_ + "\r\n" + headers_ + "Connection: close\r\n\r\n";
    if (client_->write(reinterpret_cast<const uint8_t*>(request.c_str()), request.length()) != request.length()) {
        return HTTPC_ERROR_SEND_HEADER_FAILED;
    }

    // Status line and headers up to the empty line; the headers themselves are not needed
    String head;
    while (!head.endsWith("\r\n\r\n")) {
        int c = client_->read();
        if (c < 0) return head.isEmpty() ? HTTPC_ERROR_READ_TIMEOUT : HTTPC_ERROR_NO_HTTP_SERVER;
        if (head.length() >= MAX_HEADER_BYTES) return HTTPC_ERROR_NO_HTTP_SERVER;
        head += static_cast<char>(c);
    }
    // "HTTP/1.x NNN reason"
    int space = head.indexOf(' ');
    if (!head.startsWith("HTTP/") || space < 0) return HTTPC_ERROR_NO_HTTP_SERVER;
    int status = static_cast<int>(head.substring(space + 1, space + 4).toInt());
    return status > 0 ? status : HTTPC_ERROR_NO_HTTP_SERVER;
}

void HTTPClient::end() {
    if (client_) client_->stop();
    client_ = nullptr;
}
