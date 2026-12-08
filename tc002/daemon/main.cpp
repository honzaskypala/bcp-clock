// BCP Clock daemon for the Ulanzi TC002: entry point
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <Arduino.h>
#include <bcpevent.h>
#include <config.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <policy.h>
#include <string>
#include <unistd.h>
#include "frameoutput.h"
#include "screen.h"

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

// Address of the config page: first IPv4 address that is not loopback, and the port of the config server
static std::string configPageUrl() {
    std::string ip = "127.0.0.1";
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
    return "http://" + ip + ":" + std::to_string(WebServer::port80Replacement);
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

// Shows the configured event on the clock at host until killed: BCP refresh every minute, frames pushed when
// they change. The stock firmware reports no buttons to start the config page, so it runs for 5 minutes after
// the start (a power cycle opens it again; its address scrolls once) and while the event ID is invalid
static int runEvent(const char* host) {
    std::unique_ptr<FrameOutput> output;
    while (!(output = detectFrameOutput(host, "bcp"))) {
        printf("no display firmware API at %s, retrying\n", host);
        sleep(5);
    }
    printf("display firmware: %s, settings in %s\n", output->name(), Preferences::storageDir().c_str());
    Config.startConfigServer();
    printf("config page: %s\n", configPageUrl().c_str());
    BCPEvent.setID(Config.eventId());
    Tc002Screen screen;
    screen.showConfigPage(nullptr, configPageUrl());
    bool configPageOpen = true;
    DisplayMemory memory;
    unsigned long refreshedAt = 0;
    bool refreshNow = true;
    for (;;) {
        Config.handleClient();
        if (Config.configUpdated) {
            Config.configUpdated = false;
            if (Config.eventId() != BCPEvent.fullId()) {
                printf("event ID changed\n");
                BCPEvent.setID(Config.eventId());
                refreshNow = true;
            } else if (screen.state() == DISPLAY_EVENT_COUNTDOWN) {
                screen.updateCountdown(eventCountdown());  // thresholds
            }
        }
        if (refreshNow || millis() - refreshedAt >= REFRESH_MS) {
            refreshNow = false;
            refreshedAt = millis();
            bool ok = BCPEvent.refreshData();
            printf("refresh: status %d%s\n", BCPEvent.lastStatus(), ok ? "" : " (failed)");
            updateScreen(screen, memory);
        } else if (screen.redrawRequested) {
            updateScreen(screen, memory);  // config page address scrolled once
        }
        if (configPageOpen != Config.isConfigServerRunning()) {
            configPageOpen = !configPageOpen;
            printf("config page %s\n", configPageOpen ? "opened" : "closed");
        }
        if (screen.tick(millis(), time(nullptr)) && !output->show(screen.frame())) {
            printf("frame refused\n");
        }
        usleep(20000);
    }
}

static int printUsage(const char* name) {
    fprintf(stderr, "Usage: %s --version | --fetch <event id or URL> | --run <clock host>\n"
                    "Settings in $BCP_DATA_DIR (default /data/bcp), config page on port $BCP_CONFIG_PORT (default 8080)\n", name);
    return 1;
}

int main(int argc, char** argv) {
    signal(SIGPIPE, SIG_IGN);  // a closed connection must not kill the daemon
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
    return printUsage(argv[0]);
}
