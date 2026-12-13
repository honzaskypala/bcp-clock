// Tests of the TC002 WebServer shim: a normal request, a slow client, a request that is too large
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <string>
#include <WebServer.h>

void setUp() {}
void tearDown() {}

static const uint16_t TEST_PORT = 18123;

static long nowMs() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int connectClient() {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(TEST_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

// A client that sends the given text, one chunk after the other with a pause, in its own thread
struct Sender {
    std::string text;
    size_t chunk;
    unsigned pauseMs;
    std::string reply;
};

static void* runSender(void* arg) {
    Sender* s = static_cast<Sender*>(arg);
    int fd = connectClient();
    if (fd < 0) return nullptr;
    for (size_t i = 0; i < s->text.size(); i += s->chunk) {
        if (send(fd, s->text.data() + i, s->text.size() - i < s->chunk ? s->text.size() - i : s->chunk,
                 MSG_NOSIGNAL) <= 0) break;
        usleep(s->pauseMs * 1000);
    }
    char buffer[512];
    ssize_t n;
    struct timeval tv = {5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    while ((n = recv(fd, buffer, sizeof(buffer), 0)) > 0) s->reply.append(buffer, n);
    close(fd);
    return nullptr;
}

// One handleClient() against a sender; the connection is already queued when it accepts. Returns the time it took.
static long serveOne(WebServer& server, Sender& sender) {
    pthread_t thread;
    pthread_create(&thread, nullptr, runSender, &sender);
    usleep(100 * 1000);   // the sender has connected and started
    long start = nowMs();
    server.handleClient();
    long took = nowMs() - start;
    pthread_join(thread, nullptr);
    return took;
}

void test_normal_request_is_answered() {
    WebServer server(TEST_PORT);
    int calls = 0;
    server.on("/", HTTP_GET, [&]() { calls++; server.send(200, "text/plain", "hello"); });
    server.begin();
    Sender sender = {"GET / HTTP/1.1\r\nHost: x\r\n\r\n", 1000, 0, ""};
    serveOne(server, sender);
    TEST_ASSERT_EQUAL(1, calls);
    TEST_ASSERT_TRUE(sender.reply.find("200 OK") != std::string::npos);
    TEST_ASSERT_TRUE(sender.reply.find("hello") != std::string::npos);
}

void test_form_body_is_read() {
    WebServer server(TEST_PORT);
    String got;
    server.on("/config", HTTP_POST, [&]() { got = server.arg("red"); server.send(303); });
    server.begin();
    Sender sender = {"POST /config HTTP/1.1\r\nContent-Length: 10\r\n\r\nred=0%3A05", 10, 20, ""};
    serveOne(server, sender);
    TEST_ASSERT_EQUAL_STRING("0:05", got.c_str());
}

// Bytes arriving one by one keep every single wait short, but the whole request has a limit
void test_request_headers_are_read() {
    WebServer server(TEST_PORT);
    String cookie, missing = "unset";
    server.on("/", HTTP_GET, [&]() {
        cookie = server.header("Cookie");
        missing = server.header("Authorization");
        server.send(204);
    });
    server.begin();
    Sender sender = {"GET / HTTP/1.1\r\nHost: x\r\ncookie:  a=1; b=2\r\nX-Last: y\r\n\r\n", 1000, 0, ""};
    serveOne(server, sender);
    TEST_ASSERT_EQUAL_STRING("a=1; b=2", cookie.c_str());
    TEST_ASSERT_EQUAL_STRING("", missing.c_str());
}

void test_slow_client_does_not_hold_up_the_server() {
    WebServer server(TEST_PORT);
    int calls = 0;
    server.on("/", HTTP_GET, [&]() { calls++; server.send(200, "text/plain", "late"); });
    server.begin();
    std::string text = "GET / HTTP/1.1\r\nX-Slow: ";
    text.append(200, 'a');   // never ends: 200 bytes, 1 byte per 100 ms = 20 s
    Sender sender = {text, 1, 100, ""};
    long took = serveOne(server, sender);
    TEST_ASSERT_LESS_THAN(4500, took);
    TEST_ASSERT_GREATER_OR_EQUAL(2500, took);   // it waited for the request, up to its limit
    TEST_ASSERT_EQUAL(0, calls);
}

void test_too_large_request_gets_413() {
    WebServer server(TEST_PORT);
    int calls = 0;
    server.on("/config", HTTP_POST, [&]() { calls++; server.send(303); });
    server.begin();
    Sender sender = {"POST /config HTTP/1.1\r\nContent-Length: 100000\r\n\r\nred=1", 1000, 0, ""};
    serveOne(server, sender);
    TEST_ASSERT_EQUAL(0, calls);
    TEST_ASSERT_TRUE(sender.reply.find("413") != std::string::npos);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_normal_request_is_answered);
    RUN_TEST(test_form_body_is_read);
    RUN_TEST(test_request_headers_are_read);
    RUN_TEST(test_slow_client_does_not_hold_up_the_server);
    RUN_TEST(test_too_large_request_gets_413);
    return UNITY_END();
}
