// BCP Clock daemon for the Ulanzi TC002: entry point
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <Arduino.h>
#include <bcpevent.h>
#include <config.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <policy.h>
#include <atomic>
#include <pthread.h>
#include <string>
#include <unistd.h>
#include <buttons.h>
#include "frameoutput.h"
#include "inputkeys.h"
#include "stocklog.h"
#include <appfocus.h>
#include "screen.h"
#include "timermodes.h"
#include <modeid.h>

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

// ---- BCP mode on the display ----

static const unsigned long REFRESH_MS = 60000;
static const char* BCP_MODE_NAME = "BCP mode";  // as the TC001
static volatile sig_atomic_t stopRequested = 0;
static void trimLog();

// A log line with UTC time
static void logLine(const char* fmt, ...) {
    time_t now = time(nullptr);
    char stamp[24];
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", gmtime(&now));
    printf("%s ", stamp);
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    putchar('\n');
}

// The system clock is set (SNTP of the display firmware); the TC002 starts in 1970 and has no RTC. Same limit as
// getLocalTime() on the ESP32
static bool isTimeValid() {
    time_t now = time(nullptr);
    struct tm t;
    return gmtime_r(&now, &t) && t.tm_year > 2016 - 1900;
}

// First IPv4 address that is not loopback, empty without a network
static std::string localIp() {
    std::string ip;
    struct ifaddrs* addrs = nullptr;
    if (getifaddrs(&addrs) == 0) {
        for (struct ifaddrs* a = addrs; a; a = a->ifa_next) {
            if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
            char text[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &reinterpret_cast<struct sockaddr_in*>(a->ifa_addr)->sin_addr, text, sizeof(text));
            if (strncmp(text, "127.", 4) != 0) {
                ip = text;
                break;
            }
        }
        freeifaddrs(addrs);
    }
    return ip;
}

// Address of the config page: local IP address and the port of the config server
static std::string configPageUrl() {
    std::string ip = localIp();
    return "http://" + (ip.empty() ? std::string("127.0.0.1") : ip) + ":" + std::to_string(WebServer::port80Replacement);
}

static CountdownDisplay eventCountdown() {
    CountdownDisplay c;
    CountdownTimer& t = c.timers[0];
    t.length = BCPEvent.timerLength();
    t.startPhase = true;  // remaining above the length = time to the round start
    if (BCPEvent.isTimerPaused()) {
        t.phase = TIMER_PAUSED;
        t.remaining = BCPEvent.pausedTimeRemaining();
    } else {
        t.phase = TIMER_RUNNING;
        t.endEpoch = BCPEvent.roundEndEpoch();
    }
    c.yellowThreshold = Config.yellowThreshold();
    c.redThreshold = Config.redThreshold();
    c.currentRound = BCPEvent.currentRound();
    c.numberOfRounds = BCPEvent.numberOfRounds();
    return c;
}

// ---- BCP refresh in its own thread ----

// One BCPEvent.refreshData() (HTTPS, ~1 s) in a thread so the display keeps moving; while it runs, only that
// thread touches BCPEvent
class Refresher {
public:
    bool isRunning() const { return running_; }
    bool isDone() const { return done_; }
    bool isOk() const { return ok_; }

    bool start() {
        done_ = false;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 512 * 1024);  // TLS handshake and JSON parsing; musl gives 128 KB
        running_ = pthread_create(&thread_, &attr, run, this) == 0;
        pthread_attr_destroy(&attr);
        return running_;
    }

    void join() {
        if (!running_) return;
        pthread_join(thread_, nullptr);
        running_ = false;
    }

private:
    pthread_t thread_;
    bool running_ = false;
    std::atomic<bool> done_{false};
    bool ok_ = false;  // read after join()

    static void* run(void* self) {
        Refresher* r = static_cast<Refresher*>(self);
        r->ok_ = BCPEvent.refreshData();
        r->done_ = true;
        return nullptr;
    }
};

// Decision of what to show after a refresh, as the BCP mode of the TC001 (lib/core/policy)
static void updateScreen(Tc002Screen& screen, DisplayMemory& memory) {
    DisplayInputs in;
    in.state = screen.state();
    in.redrawRequested = screen.redrawRequested;
    screen.redrawRequested = false;
    in.valid = BCPEvent.isValid();
    in.invalid = BCPEvent.isInvalid();
    in.started = BCPEvent.isStarted();
    in.ended = BCPEvent.isEnded();
    in.timerLength = BCPEvent.timerLength();
    in.name = BCPEvent.name();
    in.currentRound = BCPEvent.currentRound();
    DisplayDecision d = decideDisplay(in, memory);
    if (d.restartConfigServer && Config.isConfigServerRunning()) {
        // event ID became valid: the config page closes 5 minutes from now
        Config.stopConfigServer();
        Config.startConfigServer();
    }
    switch (d.action) {
        case SHOW_EVENT_NAME:      screen.showEventName(BCPEvent.name()); break;
        case SHOW_EVENT_ROUND:     screen.showEventRound(BCPEvent.currentRound()); break;
        case SHOW_COUNTDOWN:       screen.showCountdown(eventCountdown()); break;
        case SHOW_SPLASH:          screen.showMessage("BCP Clock", 0xFFFF, DISPLAY_BOOT); break;
        case SHOW_CONFIG_REQUIRED:
            // invalid event ID: the config page runs with no timeout until a valid one is set
            Config.stopConfigServer();
            Config.startConfigServer(0);
            screen.showConfigPage("Invalid event ID", configPageUrl());
            break;
        case SHOW_NOTHING_NEW:
            if (screen.state() == DISPLAY_EVENT_COUNTDOWN) screen.updateCountdown(eventCountdown());
            break;
    }
}

// Shows the modes of the TC001 on the clock at host until SIGTERM/SIGINT; frames pushed when they change. BCP mode:
// refresh every minute. The config page runs for 5 minutes after the start and after a long middle press (its
// address scrolls once), and with no timeout while the event ID is invalid. The buttons act as on the TC001 only
// while the user has entered our app in the stock UI (long knob press on it; the knob stays with the stock UI);
// inside it a short knob press switches the mode, the middle button does not.
// After a boot it first waits for the display firmware, a network address and a set clock.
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
    Config.startConfigServer();
    logLine("config page: %s", configPageUrl().c_str());
    BCPEvent.setID(Config.eventId());
    Tc002Screen screen;
    screen.showConfigPage(nullptr, configPageUrl());
    bool configPageOpen = true;
    DisplayMemory memory;
    unsigned long refreshedAt = 0;
    bool refreshNow = true;
    Refresher refresher;
    Tc002Keys keys;
    keys.update();
    if (!keys.isAvailable()) logLine("no buttons (input device not found)");
    StockLog stockLog("bcp");
    AppFocus focus;
    PressDetector knobPress(keys.isPressed(TC002_KEY_KNOB), KNOB_LONG_PRESS_MS);
    PressDetector minusPress(keys.isPressed(TC002_KEY_MINUS));
    PressDetector middlePress(keys.isPressed(TC002_KEY_MIDDLE));  // long = MID_LONG_PRESS_MS, as the TC001
    PressDetector plusPress(keys.isPressed(TC002_KEY_PLUS));
    // ---- Modes: BCP (timerMode nullptr), offline, chess clock; the order of the TC001 ----
    OfflineTimerMode offlineMode;
    ChessTimerMode chessMode;
    const ModeId modeIds[] = {MODE_BCP, MODE_OFFLINE, MODE_CHESS};
    TimerMode* const timerModes[] = {nullptr, &offlineMode, &chessMode};
    const int modeCount = sizeof(modeIds) / sizeof(modeIds[0]);
    int modeIndex = findModeIndex(modeIds, modeCount, Config.mode());
    TimerMode* timerMode = timerModes[modeIndex];
    if (timerMode) timerMode->enter();
    logLine("mode: %s", timerMode ? timerMode->name() : BCP_MODE_NAME);
    while (!stopRequested) {
        Config.handleClient();
        bool refreshing = refresher.isRunning();
        if (refreshing && refresher.isDone()) {
            refresher.join();
            refreshing = false;
            logLine("refresh: status %d%s", BCPEvent.lastStatus(), refresher.isOk() ? "" : " (failed)");
            if (!timerMode) updateScreen(screen, memory);
        }
        if (!refreshing && Config.configUpdated) {
            Config.configUpdated = false;
            if (Config.eventId() != BCPEvent.fullId()) {
                logLine("event ID changed");
                BCPEvent.setID(Config.eventId());
                refreshNow = true;
            }
            if (timerMode) timerMode->onConfigUpdated();
            if (screen.state() == DISPLAY_EVENT_COUNTDOWN) {
                screen.updateCountdown(timerMode ? timerMode->countdown() : eventCountdown());  // thresholds
            }
        }
        if (timerMode) {
            if (screen.redrawRequested) {  // after the config page address or the mode name
                screen.redrawRequested = false;
                screen.showCountdown(timerMode->countdown());
            }
        } else if (!refreshing && (refreshNow || millis() - refreshedAt >= REFRESH_MS)) {
            refreshNow = false;
            refreshedAt = millis();
            if (!refresher.start()) logLine("refresh thread not started");
        } else if (!refreshing && screen.redrawRequested) {
            updateScreen(screen, memory);  // config page address or mode name finished
        }
        // ---- Buttons ----
        unsigned long now = millis();
        bool wasEntered = focus.isEntered();
        bool wasShown = focus.isShown();
        for (StockLogEvent e = stockLog.next(); e != STOCK_LOG_NONE; e = stockLog.next()) {
            if (e == STOCK_LOG_APP_SHOWN) focus.onOurAppShown(now);
            if (e == STOCK_LOG_APP_HIDDEN) focus.onOurAppHidden(now);
            if (e == STOCK_LOG_VOLUME) focus.onVolumeLogged();
        }
        keys.update();
        PressKind knob = knobPress.update(keys.isPressed(TC002_KEY_KNOB), now);
        bool switchMode = knob == PRESS_SHORT && focus.isEntered();
        if (knob == PRESS_SHORT && !focus.isEntered()) focus.onKnobShortPress();
        if (knob == PRESS_LONG) focus.onKnobLongPress(now);
        if (focus.isShown() != wasShown) logLine("our app %s", focus.isShown() ? "shown" : "hidden");
        if (focus.isEntered() != wasEntered) logLine("%s our app", focus.isEntered() ? "entered" : "left");
        ButtonEvent button = BUTTON_NONE;
        if (minusPress.update(keys.isPressed(TC002_KEY_MINUS), now) == PRESS_DOWN) button = BUTTON_LEFT;
        if (plusPress.update(keys.isPressed(TC002_KEY_PLUS), now) == PRESS_DOWN) button = BUTTON_RIGHT;
        PressKind middle = middlePress.update(keys.isPressed(TC002_KEY_MIDDLE), now);
        if (middle == PRESS_SHORT) button = BUTTON_MID_SHORT;
        if (middle == PRESS_LONG) button = BUTTON_MID_LONG;
        if (switchMode) {
            modeIndex = nextModeIndex(modeIndex, modeCount);
            timerMode = timerModes[modeIndex];
            Config.setMode(modeIds[modeIndex]);
            if (timerMode) timerMode->enter();
            else refreshNow = true;
            screen.redrawRequested = false;  // the mode draws when its name finishes
            screen.showModeName(timerMode ? timerMode->name() : BCP_MODE_NAME, now);
            logLine("mode: %s", timerMode ? timerMode->name() : BCP_MODE_NAME);
        }
        if (button != BUTTON_NONE && focus.isEntered()) {
            // as the TC001: a button ends the mode name and does its usual action too
            if (screen.state() == DISPLAY_MODE_NAME) screen.finishMessage();
            if (button == BUTTON_MID_LONG) {
                if (screen.state() != DISPLAY_CONFIG_REQUIRED) {
                    // with an invalid event ID the page already runs with no timeout and its address loops
                    Config.startConfigServer();
                    screen.showConfigPage(nullptr, configPageUrl());
                    logLine("middle long press: config page for 5 minutes");
                }
            } else if (timerMode) {
                // the short middle press never switches the mode here (lib/core gives TIMER_NEXT_MODE then)
                if (timerMode->onButton(button)) {
                    if (screen.state() == DISPLAY_EVENT_COUNTDOWN) screen.updateCountdown(timerMode->countdown());
                    else if (!isMessageShown(screen.state())) screen.redrawRequested = true;
                }
            } else if (button == BUTTON_RIGHT) {
                refreshNow = true;  // as BcpMode on the TC001
            }
        }
        if (configPageOpen != Config.isConfigServerRunning()) {
            configPageOpen = !configPageOpen;
            logLine("config page %s", configPageOpen ? "opened" : "closed");
        }
        if (screen.tick(millis(), time(nullptr)) && !output->show(screen.frame())) {
            logLine("frame refused");
        }
        trimLog();
        usleep(20000);
    }
    refresher.join();
    logLine("stopping");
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
