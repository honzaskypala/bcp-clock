// Services of the stock UI on the TC002 (sound, battery), reached through the bootstrap library inside it
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "uiservice.h"

#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

// Keep in step with devices/tc002/bootstrap/bcpboot.c
static const char SERVICE_SOCKET[] = "bcp-ui";  // abstract name
static const char COMMAND_ALARM_START = 'A';
static const char COMMAND_ALARM_STOP = 'S';
static const char COMMAND_BATTERY = 'B';

Tc002UiService::Tc002UiService() : fd_(socket(AF_UNIX, SOCK_DGRAM, 0)) {
    if (fd_ < 0) return;
    fcntl(fd_, F_SETFD, FD_CLOEXEC);  // not inherited by the stock log reader
    // an address of our own (Linux autobind), so the bootstrap can answer
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    bind(fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr.sun_family));
}

Tc002UiService::~Tc002UiService() {
    if (fd_ >= 0) close(fd_);
}

void Tc002UiService::startAlarm() { send(COMMAND_ALARM_START); }

void Tc002UiService::stopAlarm() { send(COMMAND_ALARM_STOP); }

void Tc002UiService::requestBattery() { send(COMMAND_BATTERY); }

bool Tc002UiService::pollBattery(int& percent) {
    if (fd_ < 0) return false;
    int32_t answer;
    bool received = false;
    while (recv(fd_, &answer, sizeof(answer), MSG_DONTWAIT) == sizeof(answer)) {  // the newest answer counts
        percent = answer;
        received = true;
    }
    return received;
}

void Tc002UiService::send(char command) {
    if (fd_ < 0) return;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path + 1, SERVICE_SOCKET, sizeof(SERVICE_SOCKET) - 1);
    socklen_t length = offsetof(struct sockaddr_un, sun_path) + 1 + sizeof(SERVICE_SOCKET) - 1;
    sendto(fd_, &command, 1, MSG_DONTWAIT, reinterpret_cast<struct sockaddr*>(&addr), length);
}
