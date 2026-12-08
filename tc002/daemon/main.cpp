// BCP Clock daemon for the Ulanzi TC002: entry point
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <Arduino.h>
#include <bcpevent.h>
#include <policy.h>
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

static const long YELLOW_THRESHOLD = 600;  // config defaults of the TC001 (settings come later)
static const long RED_THRESHOLD = 0;
static const unsigned long REFRESH_MS = 60000;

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
    c.yellowThreshold = YELLOW_THRESHOLD;
    c.redThreshold = RED_THRESHOLD;
    c.currentRound = BCPEvent.currentRound();
    c.numberOfRounds = BCPEvent.numberOfRounds();
    return c;
}

// Decision of what to show after a refresh, as the BCP mode of the TC001 (lib/core/policy)
static void updateScreen(Tc002Screen& screen, DisplayMemory& memory) {
    DisplayInputs in;
    in.state = screen.state();
    in.redrawRequested = false;
    in.valid = BCPEvent.isValid();
    in.invalid = BCPEvent.isInvalid();
    in.started = BCPEvent.isStarted();
    in.ended = BCPEvent.isEnded();
    in.timerLength = BCPEvent.timerLength();
    in.name = BCPEvent.name();
    in.currentRound = BCPEvent.currentRound();
    switch (decideDisplay(in, memory).action) {
        case SHOW_EVENT_NAME:      screen.showEventName(BCPEvent.name()); break;
        case SHOW_EVENT_ROUND:     screen.showEventRound(BCPEvent.currentRound()); break;
        case SHOW_COUNTDOWN:       screen.showCountdown(eventCountdown()); break;
        case SHOW_SPLASH:          screen.showMessage("BCP Clock", 0xFFFF, DISPLAY_BOOT); break;
        case SHOW_CONFIG_REQUIRED: screen.showMessage("Invalid event ID", 0xF800, DISPLAY_CONFIG_REQUIRED); break;
        case SHOW_NOTHING_NEW:
            if (screen.state() == DISPLAY_EVENT_COUNTDOWN) screen.updateCountdown(eventCountdown());
            break;
    }
}

// Shows the event on the clock at host until killed: BCP refresh every minute, frames pushed when they change
static int runEvent(const char* host, const char* eventId) {
    std::unique_ptr<FrameOutput> output;
    while (!(output = detectFrameOutput(host, "bcp"))) {
        printf("no display firmware API at %s, retrying\n", host);
        sleep(5);
    }
    printf("display firmware: %s\n", output->name());
    BCPEvent.setID(eventId);
    Tc002Screen screen;
    DisplayMemory memory;
    unsigned long refreshedAt = 0;
    bool refreshed = false;
    for (;;) {
        if (!refreshed || millis() - refreshedAt >= REFRESH_MS) {
            refreshed = true;
            refreshedAt = millis();
            bool ok = BCPEvent.refreshData();
            printf("refresh: status %d%s\n", BCPEvent.lastStatus(), ok ? "" : " (failed)");
            updateScreen(screen, memory);
        }
        if (screen.tick(millis(), time(nullptr)) && !output->show(screen.frame())) {
            printf("frame refused\n");
        }
        usleep(20000);
    }
}

static int printUsage(const char* name) {
    fprintf(stderr, "Usage: %s --version | --fetch <event id or URL> | --run <clock host> <event id or URL>\n", name);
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
    if (argc == 4 && strcmp(argv[1], "--run") == 0) {
        return runEvent(argv[2], argv[3]);
    }
    return printUsage(argv[0]);
}
