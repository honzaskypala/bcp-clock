// BCP Clock daemon for the Ulanzi TC002: entry point
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <Arduino.h>
#include <bcpevent.h>
#include <config.h>
#include <unistd.h>
#include <modelist.h>
#include "frameoutput.h"
#include "logline.h"
#include "tc002hw.h"

#ifndef BCP_VERSION
#define BCP_VERSION "dev"
#endif

// ---- Commands ----

// One refresh from BCP, printed: checks TLS, HTTP and parsing on the device
static int fetchEvent(const char* eventId) {
    BCPEvent.setID(eventId);
    unsigned long start = millis();
    bool ok = BCPEvent.refreshData();
    printf("status %d (%s) in %lu ms\n", BCPEvent.lastStatus(), ok ? "ok" : "failed", millis() - start);
    if (!BCPEvent.isValid()) {
        printf("event id %s\n", BCPEvent.isInvalid() ? "invalid" : "unknown");
        return ok ? 0 : 1;
    }
    printf("event '%s' started %d ended %d round %d/%d\n", BCPEvent.name().c_str(), BCPEvent.isStarted(),
           BCPEvent.isEnded(), BCPEvent.currentRound(), BCPEvent.numberOfRounds());
    printf("timer length %u s, %s .. %s, end epoch %lld, paused %d (%u s left)\n", (unsigned)BCPEvent.timerLength(),
           BCPEvent.roundStartTime().c_str(), BCPEvent.roundEndTime().c_str(), (long long)BCPEvent.roundEndEpoch(),
           BCPEvent.isTimerPaused(), (unsigned)BCPEvent.pausedTimeRemaining());
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    printf("peak RSS %ld (KB on Linux, bytes on macOS)\n", (long)usage.ru_maxrss);
    return ok ? 0 : 1;
}

// ---- Modes on the display ----

static volatile sig_atomic_t stopRequested = 0;
static void trimLog();

// The system clock is set (SNTP of the display firmware); the TC002 starts in 1970 and has no RTC. Same limit as
// getLocalTime() on the ESP32
static bool isTimeValid() {
    time_t now = time(nullptr);
    struct tm t;
    return gmtime_r(&now, &t) && t.tm_year > 2016 - 1900;
}

static int currentMode = 0;  // index in modes[] (lib/modes/modelist.h)

// Short knob press inside our app (BUTTON_MODE); the middle button never switches the mode here
static void switchToNextMode(Hw& hw) {
    int next = nextModeIndex(currentMode, MODE_COUNT);
    if (next == currentMode) return;
    modes[currentMode]->leave(hw);
    currentMode = next;
    Config.setMode(modes[currentMode]->id());
    hw.redrawRequested = false;  // the mode draws when its name finishes
    hw.showModeName(modes[currentMode]->name());
    modes[currentMode]->enter(hw);
    logLine("mode: %s", modes[currentMode]->name());
}

// Long middle press: config page for 5 minutes, its address scrolls once
static void startConfigPage(Hw& hw) {
    // with an invalid event ID the page already runs with no timeout and its address loops
    if (hw.displayState == DISPLAY_CONFIG_REQUIRED) return;
    Config.startConfigServer();
    hw.showConfigServerAddress();
    logLine("middle long press: config page for 5 minutes");
}

static void handleButtons(Hw& hw) {
    for (ButtonEvent event = hw.nextButtonEvent(); event != BUTTON_NONE; event = hw.nextButtonEvent()) {
        if (event == BUTTON_MODE) {
            switchToNextMode(hw);
        } else if (event == BUTTON_MID_LONG) {
            startConfigPage(hw);
        } else {
            modes[currentMode]->onButton(hw, event);  // MODE_NEXT (short middle press) ignored
        }
    }
}

// Shows the modes of the TC001 (lib/modes) on the clock at host until SIGTERM/SIGINT. The config page runs for
// 5 minutes after the start and after a long middle press (its address scrolls once), and with no timeout while the
// event ID is invalid. The buttons act as on the TC001 only while the user has entered our app in the stock UI
// (long knob press on it; the knob stays with the stock UI); inside it a short knob press switches the mode, the
// middle button does not. After a boot it first waits for the display firmware, a network address and a set clock.
static int runEvent(const char* host) {
    std::unique_ptr<FrameOutput> output;
    bool logged = false;
    while (!stopRequested && !(output = detectFrameOutput(host, "bcp"))) {
        if (!logged) logLine("no display firmware API at %s yet, retrying", host);
        logged = true;
        sleep(2);
    }
    logged = false;
    while (!stopRequested && (localIp().empty() || !isTimeValid())) {
        if (!logged) logLine("waiting for a network address and the time");
        logged = true;
        sleep(1);
    }
    if (stopRequested) return 0;
    logLine("display firmware: %s, settings in %s", output->name(), Preferences::storageDir().c_str());
    Tc002Hw hw(*output);
    Config.startConfigServer();
    logLine("config page: %s", configPageUrl().c_str());
    hw.showConfigServerAddress();
    bool configPageOpen = true;
    if (!hw.start()) {
        logLine("display thread not started");
        return 1;
    }
    ModeId ids[MODE_COUNT];
    for (int i = 0; i < MODE_COUNT; i++) ids[i] = modes[i]->id();
    currentMode = findModeIndex(ids, MODE_COUNT, Config.mode());
    Config.setMode(modes[currentMode]->id());
    hw.redrawRequested = false;  // the mode draws when the config page address finishes
    modes[currentMode]->enter(hw);
    logLine("mode: %s", modes[currentMode]->name());
    while (!stopRequested) {
        Config.handleClient();
        if (Config.configUpdated) {
            Config.configUpdated = false;
            modes[currentMode]->onConfigUpdated(hw);
        }
        handleButtons(hw);
        modes[currentMode]->tick(hw);  // BCP mode: refresh every minute, blocks for its duration
        if (configPageOpen != Config.isConfigServerRunning()) {
            configPageOpen = !configPageOpen;
            logLine("config page %s", configPageOpen ? "opened" : "closed");
        }
        trimLog();
        usleep(10000);
    }
    logLine("stopping");
    hw.stop();
    Config.stopConfigServer();
    output->remove();
    return 0;
}

// ---- Started by the bootstrap of the res image ----

static const char* LOG_PATH = "/tmp/bcpd.log";       // RAM, not the flash
static const char* PID_PATH = "/tmp/bcpd.pid";       // locked by the running instance
static const off_t LOG_LIMIT = 256 * 1024;
static bool trimLogEnabled = false;

// The log in /tmp is emptied when it grows over the limit (a daemon running for weeks)
static void trimLog() {
    struct stat st;
    if (trimLogEnabled && fstat(STDOUT_FILENO, &st) == 0 && st.st_size > LOG_LIMIT) {
        fflush(stdout);
        if (ftruncate(STDOUT_FILENO, 0) == 0) logLine("log trimmed");
    }
}

// Detached from the caller (setsid, also when started from an adb shell), output to the log, one instance only:
// the bootstrap starts the daemon again whenever the stock UI restarts. A second instance waits up to 10 s for
// the lock (a daemon being replaced is stopping), then gives up.
static int runFromBootstrap() {
    signal(SIGHUP, SIG_IGN);  // the caller's session may end before setsid() in the child
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (pid > 0) return 0;
    setsid();
    for (int fd = 3; fd < 1024; fd++) close(fd);  // nothing inherited from the stock UI or the shell
    int nul = open("/dev/null", O_RDONLY);
    if (nul >= 0) {
        dup2(nul, STDIN_FILENO);
        if (nul > STDERR_FILENO) close(nul);
    }
    int log = open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (log >= 0) {
        dup2(log, STDOUT_FILENO);
        dup2(log, STDERR_FILENO);
        if (log > STDERR_FILENO) close(log);
        trimLogEnabled = true;
    }
    int lock = open(PID_PATH, O_RDWR | O_CREAT, 0644);
    if (lock < 0) return 1;
    int tries = 0;
    while (flock(lock, LOCK_EX | LOCK_NB) != 0) {
        if (++tries > 100) {
            logLine("another instance runs, exiting");
            return 0;
        }
        usleep(100000);
    }
    char text[16];
    int len = snprintf(text, sizeof(text), "%d\n", (int)getpid());
    if (ftruncate(lock, 0) != 0 || write(lock, text, len) != len) return 1;
    logLine("bcpd " BCP_VERSION " started, pid %d", (int)getpid());
    return runEvent("127.0.0.1");  // the display firmware runs on this device
}

static int printUsage(const char* name) {
    fprintf(stderr, "Usage: %s --version | --fetch <event id or URL> | --run <clock host> | --from-bootstrap\n"
                    "Settings in $BCP_DATA_DIR (default /data/bcp), config page on port $BCP_CONFIG_PORT (default 8080)\n", name);
    return 1;
}

static void requestStop(int) {
    stopRequested = 1;
}

int main(int argc, char** argv) {
    signal(SIGPIPE, SIG_IGN);  // a closed connection must not kill the daemon
    signal(SIGTERM, requestStop);  // removes the app from the display before exiting
    signal(SIGINT, requestStop);
    setvbuf(stdout, nullptr, _IOLBF, 0);  // log lines appear at once also in a pipe or file
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("bcpd " BCP_VERSION "\n");
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--fetch") == 0) {
        return fetchEvent(argv[2]);
    }
    if (getenv("BCP_CONFIG_PORT")) {  // e.g. on a computer where 8080 is taken
        WebServer::port80Replacement = static_cast<uint16_t>(atoi(getenv("BCP_CONFIG_PORT")));
    }
    if (argc == 3 && strcmp(argv[1], "--run") == 0) {
        return runEvent(argv[2]);
    }
    if (argc == 2 && strcmp(argv[1], "--from-bootstrap") == 0) {
        return runFromBootstrap();
    }
    return printUsage(argv[0]);
}
