// BCP Clock daemon for the Ulanzi TC002: entry point
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <Arduino.h>
#include <bcpevent.h>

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

static int printUsage(const char* name) {
    fprintf(stderr, "Usage: %s --version | --fetch <event id or URL>\n", name);
    return 1;
}

int main(int argc, char** argv) {
    signal(SIGPIPE, SIG_IGN);  // a closed connection must not kill the daemon
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("bcpd " BCP_VERSION "\n");
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--fetch") == 0) {
        return fetchEvent(argv[2]);
    }
    return printUsage(argv[0]);
}
