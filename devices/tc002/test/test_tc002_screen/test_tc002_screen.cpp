// Tests of the TC002 screen: threshold signals requested by the countdown redraw
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include "../../daemon/screen.h"

void setUp() {}
void tearDown() {}

static const time_t START = 1765000000;

static CountdownDisplay runningCountdown(long remaining) {
    CountdownDisplay countdown;
    countdown.timers[0].phase = TIMER_RUNNING;
    countdown.timers[0].endEpoch = START + remaining;
    countdown.timers[0].length = 3600;
    countdown.yellowThreshold = 600;
    countdown.redThreshold = 0;
    return countdown;
}

// Redraws the countdown at now and returns the signal requested (taken, as Tc002Hw does)
static BeepSignal beepAt(Tc002Screen& screen, time_t now) {
    screen.tick(0, now);
    BeepSignal signal = screen.beepRequest;
    screen.beepRequest = BEEP_NONE;
    return signal;
}

void test_yellow_threshold_crossed_beeps_once() {
    Tc002Screen screen;
    screen.showCountdown(runningCountdown(601));
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START));        // 601 s
    TEST_ASSERT_EQUAL(BEEP_YELLOW, beepAt(screen, START + 1));  // 600 s
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START + 2));
}

void test_red_threshold_crossed() {
    Tc002Screen screen;
    screen.showCountdown(runningCountdown(1));
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START));
    TEST_ASSERT_EQUAL(BEEP_RED, beepAt(screen, START + 1));
}

void test_first_redraw_below_threshold_does_not_beep() {
    Tc002Screen screen;
    screen.showCountdown(runningCountdown(300));
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START));
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START + 1));
}

void test_new_countdown_does_not_beep() {
    Tc002Screen screen;
    screen.showCountdown(runningCountdown(601));
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START));
    screen.showCountdown(runningCountdown(300));  // e.g. mode switched in the middle of a round
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START + 1));
}

void test_ready_timer_does_not_beep() {
    Tc002Screen screen;
    CountdownDisplay countdown = runningCountdown(601);
    countdown.timers[0].phase = TIMER_READY;
    countdown.timers[0].remaining = 600;
    screen.showCountdown(countdown);
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START));
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START + 1));
}

void test_waiting_chess_player_crossing_beeps() {
    // the timer of the player not on turn is checked too
    Tc002Screen screen;
    CountdownDisplay countdown = runningCountdown(601);
    countdown.count = 2;
    countdown.active = 1;
    countdown.timers[1] = countdown.timers[0];
    countdown.timers[0].phase = TIMER_WAITING;
    countdown.timers[0].remaining = 700;
    screen.showCountdown(countdown);
    TEST_ASSERT_EQUAL(BEEP_NONE, beepAt(screen, START));
    TEST_ASSERT_EQUAL(BEEP_YELLOW, beepAt(screen, START + 1));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_yellow_threshold_crossed_beeps_once);
    RUN_TEST(test_red_threshold_crossed);
    RUN_TEST(test_first_redraw_below_threshold_does_not_beep);
    RUN_TEST(test_new_countdown_does_not_beep);
    RUN_TEST(test_ready_timer_does_not_beep);
    RUN_TEST(test_waiting_chess_player_crossing_beeps);
    return UNITY_END();
}
