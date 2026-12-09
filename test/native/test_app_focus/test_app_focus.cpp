// Unit tests of the TC002 stock UI focus tracking (lib/core/appfocus)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include <appfocus.h>

void setUp() {}
void tearDown() {}

// ---- Shown / hidden ----

void test_not_shown_at_start() {
    AppFocus f;
    TEST_ASSERT_FALSE(f.isShown());
    TEST_ASSERT_FALSE(f.isEntered());
}

void test_long_press_while_hidden_does_not_enter() {
    AppFocus f;
    f.onKnobLongPress(1000);
    TEST_ASSERT_FALSE(f.isEntered());
}

void test_switched_away_leaves() {
    AppFocus f;
    f.onOurAppShown();
    f.onKnobLongPress(1000);
    f.onOurAppHidden(5000);
    TEST_ASSERT_FALSE(f.isShown());
    TEST_ASSERT_FALSE(f.isEntered());
}

// ---- Enter and leave (log order as measured on the TC002) ----

void test_long_press_enters() {
    AppFocus f;
    f.onOurAppShown();
    f.onKnobLongPress(1000);
    TEST_ASSERT_TRUE(f.isEntered());
}

void test_leave_with_log_after_press() {
    AppFocus f;
    f.onOurAppShown();
    f.onKnobLongPress(1000);
    f.onKnobLongPress(5000);     // leave: toggled off
    f.onOurAppHidden(5010);      // hidden + shown again within 1 ms
    f.onOurAppShown();
    TEST_ASSERT_TRUE(f.isShown());
    TEST_ASSERT_FALSE(f.isEntered());
    f.onKnobLongPress(9000);     // enter again
    TEST_ASSERT_TRUE(f.isEntered());
}

void test_leave_with_log_before_press() {
    AppFocus f;
    f.onOurAppShown();
    f.onKnobLongPress(1000);
    f.onOurAppHidden(5000);      // the log line is read before our own long press detection
    f.onOurAppShown();
    f.onKnobLongPress(5020);
    TEST_ASSERT_FALSE(f.isEntered());
}

void test_missed_enter_corrected_by_leave_log() {
    AppFocus f;                  // started while the app was already entered: we think it is not
    f.onOurAppShown();
    f.onKnobLongPress(5000);     // the user leaves, we toggle on
    f.onOurAppHidden(5010);
    f.onOurAppShown();
    TEST_ASSERT_FALSE(f.isEntered());
}

void test_long_press_well_after_hide_toggles() {
    AppFocus f;
    f.onOurAppHidden(1000);
    f.onOurAppShown();
    f.onKnobLongPress(1000 + FOCUS_LOG_DELAY_MS);
    TEST_ASSERT_TRUE(f.isEntered());
}

void test_volume_log_cancels_enter() {
    AppFocus f;
    f.onOurAppShown();
    f.onKnobLongPress(1000);     // e.g. on the menu level: the stock UI did not enter
    f.onVolumeLogged();
    TEST_ASSERT_FALSE(f.isEntered());
    TEST_ASSERT_TRUE(f.isShown());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_not_shown_at_start);
    RUN_TEST(test_long_press_while_hidden_does_not_enter);
    RUN_TEST(test_switched_away_leaves);
    RUN_TEST(test_long_press_enters);
    RUN_TEST(test_leave_with_log_after_press);
    RUN_TEST(test_leave_with_log_before_press);
    RUN_TEST(test_missed_enter_corrected_by_leave_log);
    RUN_TEST(test_long_press_well_after_hide_toggles);
    RUN_TEST(test_volume_log_cancels_enter);
    return UNITY_END();
}
