// Unit tests of the TC002 stock UI focus tracking (lib/core/appfocus)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include <appfocus.h>

void setUp() {}
void tearDown() {}

// Our app shown on the menu level, then a short knob press to the apps level
static AppFocus onAppsLevel(unsigned long nowMs = 1000) {
    AppFocus f;
    f.onOurAppShown(nowMs);
    f.onKnobShortPress();
    return f;
}

// ---- Shown / hidden ----

void test_not_shown_at_start() {
    AppFocus f;
    TEST_ASSERT_FALSE(f.isShown());
    TEST_ASSERT_FALSE(f.isEntered());
}

void test_long_press_while_hidden_does_not_enter() {
    AppFocus f;
    f.onKnobShortPress();
    f.onKnobLongPress(1000);
    TEST_ASSERT_FALSE(f.isEntered());
}

void test_switched_away_leaves() {
    AppFocus f = onAppsLevel();
    f.onKnobLongPress(2000);
    f.onOurAppHidden(5000);
    TEST_ASSERT_FALSE(f.isShown());
    TEST_ASSERT_FALSE(f.isEntered());
}

// ---- Levels ----

void test_shown_on_menu_level() {
    AppFocus f;
    f.onOurAppShown(1000);
    TEST_ASSERT_TRUE(f.isMenuLevel());
}

void test_long_press_on_menu_level_does_nothing() {
    AppFocus f;
    f.onOurAppShown(1000);
    f.onKnobLongPress(2000);
    TEST_ASSERT_FALSE(f.isEntered());
    TEST_ASSERT_TRUE(f.isMenuLevel());
}

void test_short_press_switches_level() {
    AppFocus f = onAppsLevel();
    TEST_ASSERT_FALSE(f.isMenuLevel());
    f.onKnobShortPress();
    TEST_ASSERT_TRUE(f.isMenuLevel());
}

void test_short_press_inside_app_keeps_level() {
    AppFocus f = onAppsLevel();
    f.onKnobLongPress(2000);
    f.onKnobShortPress();        // goes to the app (mode switch)
    TEST_ASSERT_TRUE(f.isEntered());
    TEST_ASSERT_FALSE(f.isMenuLevel());
}

void test_shown_again_by_turning_is_menu_level() {
    AppFocus f = onAppsLevel();
    f.onOurAppHidden(2000);      // knob turned on: another menu
    f.onOurAppShown(2500);       // turned back
    TEST_ASSERT_TRUE(f.isMenuLevel());
}

// ---- Enter and leave (log order as measured on the TC002) ----

void test_long_press_enters() {
    AppFocus f = onAppsLevel();
    f.onKnobLongPress(2000);
    TEST_ASSERT_TRUE(f.isEntered());
}

void test_leave_with_log_after_press() {
    AppFocus f = onAppsLevel();
    f.onKnobLongPress(2000);
    f.onKnobLongPress(5000);     // leave
    f.onOurAppHidden(5010);      // hidden + shown again within 1 ms
    f.onOurAppShown(5010);
    TEST_ASSERT_TRUE(f.isShown());
    TEST_ASSERT_FALSE(f.isEntered());
    TEST_ASSERT_FALSE(f.isMenuLevel());
    f.onKnobLongPress(9000);     // enter again, still on the apps level
    TEST_ASSERT_TRUE(f.isEntered());
}

void test_leave_with_log_before_press() {
    AppFocus f = onAppsLevel();
    f.onKnobLongPress(2000);
    f.onOurAppHidden(5000);      // the log line is read before our own long press detection
    f.onOurAppShown(5000);
    f.onKnobLongPress(5020);
    TEST_ASSERT_FALSE(f.isEntered());
    TEST_ASSERT_FALSE(f.isMenuLevel());
}

void test_missed_enter_corrected_by_leave_log() {
    AppFocus f;                  // started while the app was already entered: we think it is the menu level
    f.onOurAppShown(1000);
    f.onKnobLongPress(5000);     // the user leaves
    f.onOurAppHidden(5010);
    f.onOurAppShown(5010);
    TEST_ASSERT_FALSE(f.isEntered());
    TEST_ASSERT_FALSE(f.isMenuLevel());
}

void test_long_press_well_after_hide_enters() {
    AppFocus f;
    f.onOurAppHidden(1000);
    f.onOurAppShown(1000);       // leave pair: apps level
    f.onKnobLongPress(1000 + FOCUS_LOG_DELAY_MS);
    TEST_ASSERT_TRUE(f.isEntered());
}

void test_volume_log_cancels_enter() {
    AppFocus f = onAppsLevel();
    f.onKnobLongPress(2000);
    f.onVolumeLogged();
    TEST_ASSERT_FALSE(f.isEntered());
    TEST_ASSERT_TRUE(f.isShown());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_not_shown_at_start);
    RUN_TEST(test_long_press_while_hidden_does_not_enter);
    RUN_TEST(test_switched_away_leaves);
    RUN_TEST(test_shown_on_menu_level);
    RUN_TEST(test_long_press_on_menu_level_does_nothing);
    RUN_TEST(test_short_press_switches_level);
    RUN_TEST(test_short_press_inside_app_keeps_level);
    RUN_TEST(test_shown_again_by_turning_is_menu_level);
    RUN_TEST(test_long_press_enters);
    RUN_TEST(test_leave_with_log_after_press);
    RUN_TEST(test_leave_with_log_before_press);
    RUN_TEST(test_missed_enter_corrected_by_leave_log);
    RUN_TEST(test_long_press_well_after_hide_enters);
    RUN_TEST(test_volume_log_cancels_enter);
    return UNITY_END();
}
