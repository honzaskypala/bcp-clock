// TC002 bootstrap library: loaded by the stock UI loader instead of libzkgui.so, starts the BCP daemon
// (c) 2025 Honza Skýpala
// WTFPL license applies
//
// /res/etc/EasyUI.cfg points "startupLibPath" at /res/lib/libbcpboot.so. This library has the stock UI
// (/res/lib/libzkgui.so) as a DT_NEEDED dependency, so the dynamic loader brings the stock UI in with it and
// the UI loader finds everything it looks for through our handle. The only thing we add is the constructor
// below: it starts the daemon as a detached process and returns at once, so the stock UI starts as before.
//
// Contract with the daemon: it is started at most once per UI start (the UI may be restarted by init), so the
// daemon itself must make sure only one instance runs. Nothing is started when the daemon is missing or the
// file DISABLE_PATH exists: the clock then behaves exactly like the stock firmware.
//
// UI service: the stock UI keeps the audio output (SigmaStar MI_AO) and the MCU with the battery for itself, so
// another process can neither play a sound nor read the battery. Running inside the UI process, this library
// offers both to the daemon: a thread receives one-byte commands on a UNIX datagram socket (abstract name
// SERVICE_SOCKET) and calls the UI's AudioManager and McuManager. Their symbols are looked up at run time, so a
// firmware without them only loses that service, never the UI.

#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

// Overridable for the volatile boot test, which keeps everything in /tmp (-DDAEMON_PATH=...).
#ifndef DAEMON_PATH
#define DAEMON_PATH "/data/bcp/bcpd"
#endif
#ifndef DISABLE_PATH
#define DISABLE_PATH "/data/bcp/disable"
#endif

extern char **environ;

// ---- Daemon start ----

static void redirectStdio(void) {
    int fd = open("/dev/null", O_RDWR);
    if (fd < 0) return;
    dup2(fd, 0);
    dup2(fd, 1);
    dup2(fd, 2);
    if (fd > 2) close(fd);
}

// Double fork: the daemon is re-parented to init and never becomes a zombie child of the UI process.
static void startDaemon(void) {
    if (access(DISABLE_PATH, F_OK) == 0 || access(DAEMON_PATH, X_OK) != 0) return;
    pid_t child = fork();
    if (child < 0) return;
    if (child == 0) {
        setsid();
        if (fork() == 0) {
            redirectStdio();
            char *const argv[] = {DAEMON_PATH, "--from-bootstrap", 0};
            execve(DAEMON_PATH, argv, environ);
        }
        _exit(0);
    }
    waitpid(child, 0, 0);
}

// ---- UI service ----

// Commands, one byte per datagram; keep in step with devices/tc002/daemon/uiservice.cpp
#define SERVICE_SOCKET "bcp-ui"
#define COMMAND_ALARM_START 'A'    // the stock alarm sound, repeated until COMMAND_ALARM_STOP
#define COMMAND_ALARM_STOP 'S'
#define COMMAND_BATTERY 'B'        // answered to the sender: int32 battery percent, -1 = unknown

typedef void *(*GetInstanceFn)(void);
typedef void (*MethodFn)(void *self);
typedef int (*IntGetterFn)(const void *self);

static GetInstanceFn audioInstance;  // awtrix::AudioManager::getInstance()
static MethodFn startAlarm;          // awtrix::AudioManager::startAlarmAudio()
static MethodFn stopAlarm;           // awtrix::AudioManager::stopAlarmAudio()
static const char *mcuGuard;         // guard of the static awtrix::McuManager::getInstance()::instance
static const void *mcu;              // that instance
static IntGetterFn batteryPercent;   // awtrix::McuManager::getConfirmedBatteryPercent() const

static void findUiFunctions(void) {
    audioInstance = (GetInstanceFn)dlsym(RTLD_DEFAULT, "_ZN6awtrix12AudioManager11getInstanceEv");
    startAlarm = (MethodFn)dlsym(RTLD_DEFAULT, "_ZN6awtrix12AudioManager15startAlarmAudioEv");
    stopAlarm = (MethodFn)dlsym(RTLD_DEFAULT, "_ZN6awtrix12AudioManager14stopAlarmAudioEv");
    mcuGuard = (const char *)dlsym(RTLD_DEFAULT, "_ZGVZN6awtrix10McuManager11getInstanceEvE8instance");
    mcu = dlsym(RTLD_DEFAULT, "_ZZN6awtrix10McuManager11getInstanceEvE8instance");
    batteryPercent = (IntGetterFn)dlsym(RTLD_DEFAULT, "_ZNK6awtrix10McuManager26getConfirmedBatteryPercentEv");
}

static void playAlarm(int on) {
    if (!audioInstance || !startAlarm || !stopAlarm) return;
    void *audio = audioInstance();
    if (!audio) return;
    if (on) startAlarm(audio);
    else stopAlarm(audio);
}

static int32_t readBatteryPercent(void) {
    // the instance is constructed on the first getInstance() of the UI; until then its guard is 0
    if (!mcuGuard || !mcu || !batteryPercent || *mcuGuard == 0) return -1;
    int percent = batteryPercent(mcu);
    return percent >= 0 && percent <= 100 ? percent : -1;
}

static void *runService(void *arg) {
    int fd = (int)(ptrdiff_t)arg;
    findUiFunctions();
    for (;;) {
        char command;
        struct sockaddr_un sender;
        socklen_t senderLength = sizeof(sender);
        if (recvfrom(fd, &command, 1, 0, (struct sockaddr *)&sender, &senderLength) != 1) continue;
        if (command == COMMAND_ALARM_START) playAlarm(1);
        if (command == COMMAND_ALARM_STOP) playAlarm(0);
        if (command == COMMAND_BATTERY) {
            int32_t percent = readBatteryPercent();
            sendto(fd, &percent, sizeof(percent), MSG_DONTWAIT, (struct sockaddr *)&sender, senderLength);
        }
    }
    return 0;
}

static void startService(void) {
    if (access(DISABLE_PATH, F_OK) == 0) return;
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path + 1, SERVICE_SOCKET, sizeof(SERVICE_SOCKET) - 1);  // abstract: no file, gone with the UI
    socklen_t length = offsetof(struct sockaddr_un, sun_path) + 1 + sizeof(SERVICE_SOCKET) - 1;
    pthread_t thread;
    if (bind(fd, (struct sockaddr *)&addr, length) != 0 ||
        pthread_create(&thread, 0, runService, (void *)(ptrdiff_t)fd) != 0) {
        close(fd);
        return;
    }
    pthread_detach(thread);
}

__attribute__((constructor)) static void onLoad(void) {
    startService();
    startDaemon();
}
