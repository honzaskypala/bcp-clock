// Buttons of the TC002 read from the Linux input device, next to the stock UI (which reads it too)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "inputkeys.h"

#ifdef __linux__

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const char* KEYS_DEVICE_NAME = "soc:gpio_keys_1";
static const unsigned short KNOB_KEY = KEY_UP;

// The event device with the given name, opened non-blocking; -1 if there is none
static int openInputDevice(const char* name) {
    DIR* dir = opendir("/dev/input");
    if (!dir) return -1;
    int found = -1;
    while (struct dirent* entry = readdir(dir)) {
        if (strncmp(entry->d_name, "event", 5) != 0) continue;
        char path[64];
        snprintf(path, sizeof(path), "/dev/input/%s", entry->d_name);
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        char deviceName[64] = "";
        if (ioctl(fd, EVIOCGNAME(sizeof(deviceName)), deviceName) >= 0 && strcmp(deviceName, name) == 0) {
            found = fd;
            break;
        }
        close(fd);
    }
    closedir(dir);
    return found;
}

KnobButton::KnobButton() : fd_(openInputDevice(KEYS_DEVICE_NAME)) {}

KnobButton::~KnobButton() {
    if (fd_ >= 0) close(fd_);
}

bool KnobButton::isPressed() {
    struct input_event events[16];
    ssize_t n;
    while (fd_ >= 0 && (n = read(fd_, events, sizeof(events))) > 0) {
        for (size_t i = 0; i < n / sizeof(events[0]); i++) {
            if (events[i].type == EV_KEY && events[i].code == KNOB_KEY) {
                pressed_ = events[i].value != 0;  // 1 down, 2 autorepeat, 0 up
            }
        }
    }
    return pressed_;
}

#else  // no input devices on the computer the daemon is developed on

KnobButton::KnobButton() {}
KnobButton::~KnobButton() {}
bool KnobButton::isPressed() { return false; }

#endif
