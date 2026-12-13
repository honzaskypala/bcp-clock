// Reference output of the native code for tools/tc002_awtrix_test.py: countdown texts and TC002 frames
// (c) 2025 Honza Skýpala
// WTFPL license applies
//
// One command per input line, one result per output line:
//   F remaining length paused yellow red blink startPhase ready      -> text color
//   D now count active yellow red round rounds (phase end remaining length startPhase)*count
//                                                                    -> x,y,width,rgb565; of the lit runs

#include <stdio.h>
#include <string.h>
#include "../../daemon/screen.h"

static void printFrame(const uint16_t* frame) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 52;) {
            uint16_t color = frame[y * 52 + x];
            int run = x + 1;
            while (run < 52 && frame[y * 52 + run] == color) run++;
            if (color != 0) printf("%d,%d,%d,%x;", x, y, run - x, color);
            x = run;
        }
    }
    printf("\n");
}

int main() {
    char command;
    while (scanf(" %c", &command) == 1) {
        if (command == 'F') {
            long remaining, yellow, red;
            unsigned long length;
            int paused, blink, startPhase, ready;
            if (scanf("%ld %lu %d %ld %ld %d %d %d", &remaining, &length, &paused, &yellow, &red, &blink,
                      &startPhase, &ready) != 8) return 1;
            CountdownView view = formatCountdown(remaining, length, paused, remaining, yellow, red, blink,
                                                 startPhase, ready);
            printf("%s %d\n", view.text, (int) view.color);
        } else if (command == 'D') {
            long long now;
            CountdownDisplay countdown;
            if (scanf("%lld %d %d %ld %ld %d %d", &now, &countdown.count, &countdown.active, &countdown.yellowThreshold,
                      &countdown.redThreshold, &countdown.currentRound, &countdown.numberOfRounds) != 7) return 1;
            for (int i = 0; i < countdown.count; i++) {
                int phase, startPhase;
                long long end;
                long remaining;
                unsigned long length;
                if (scanf("%d %lld %ld %lu %d", &phase, &end, &remaining, &length, &startPhase) != 5) return 1;
                countdown.timers[i].phase = (TimerPhase) phase;
                countdown.timers[i].endEpoch = end;
                countdown.timers[i].remaining = remaining;
                countdown.timers[i].length = length;
                countdown.timers[i].startPhase = startPhase;
            }
            Tc002Screen screen;
            screen.showCountdown(countdown);
            screen.tick(0, (time_t) now);
            printFrame(screen.frame());
        } else {
            return 1;
        }
    }
    return 0;
}
