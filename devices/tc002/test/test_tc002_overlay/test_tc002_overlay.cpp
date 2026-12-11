// Tests of the TC002 status overlay: indicators, entered badge, icon cycle, battery levels
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include <string.h>
#include "../../daemon/frameoutput.h"
#include "../../daemon/overlay.h"

void setUp() {}
void tearDown() {}

static uint16_t frame[FRAME_WIDTH * FRAME_HEIGHT];

static uint16_t pixel(int x, int y) { return frame[y * FRAME_WIDTH + x]; }

static void clearFrame(uint16_t color) {
    for (uint16_t& p : frame) p = color;
}

// ---- State ----

void test_nothing_active_draws_nothing() {
    OverlayInput input;
    OverlayState state = overlayState(input, 0, DISPLAY_EVENT_COUNTDOWN);
    clearFrame(0x1234);
    drawOverlay(frame, state);
    for (uint16_t p : frame) TEST_ASSERT_EQUAL_HEX16(0x1234, p);
}

void test_entered_badge_top_left_steady() {
    OverlayInput input;
    input.entered = true;
    for (unsigned long ms : {0UL, 1000UL, 2500UL}) {
        clearFrame(0);
        drawOverlay(frame, overlayState(input, ms, DISPLAY_EVENT_COUNTDOWN));
        TEST_ASSERT_EQUAL_HEX16(0x0300, pixel(0, 0));
        TEST_ASSERT_EQUAL_HEX16(0, pixel(0, 1));
    }
}

void test_indicators_stack_and_blink_badge_below() {
    OverlayInput input;
    input.indicatorActive[TC002_INDICATOR_LOW_BATTERY] = true;
    input.indicatorActive[TC002_INDICATOR_BCP] = true;
    input.entered = true;
    clearFrame(0);
    drawOverlay(frame, overlayState(input, 0, DISPLAY_EVENT_COUNTDOWN));
    TEST_ASSERT_EQUAL_HEX16(0xF800, pixel(0, 0));  // battery red
    TEST_ASSERT_EQUAL_HEX16(0xF81F, pixel(0, 1));  // BCP magenta
    TEST_ASSERT_EQUAL_HEX16(0x0300, pixel(0, 2));  // entered below them
    clearFrame(0);
    drawOverlay(frame, overlayState(input, 1000, DISPLAY_EVENT_COUNTDOWN));  // off phase of the blinking
    TEST_ASSERT_EQUAL_HEX16(0, pixel(0, 0));
    TEST_ASSERT_EQUAL_HEX16(0, pixel(0, 1));
    TEST_ASSERT_EQUAL_HEX16(0x0300, pixel(0, 2));  // the badge keeps its place
}

void test_blink_changes_state() {
    OverlayInput input;
    input.indicatorActive[TC002_INDICATOR_WIFI] = true;
    TEST_ASSERT_TRUE(overlayState(input, 0, DISPLAY_EVENT_COUNTDOWN) != overlayState(input, 1000, DISPLAY_EVENT_COUNTDOWN));
    TEST_ASSERT_TRUE(overlayState(input, 0, DISPLAY_EVENT_COUNTDOWN) == overlayState(input, 999, DISPLAY_EVENT_COUNTDOWN));
}

void test_icon_cycle_alternates_with_content() {
    OverlayInput input;
    input.iconActive[TC002_ICON_BCP] = true;
    TEST_ASSERT_EQUAL(-1, overlayState(input, 0, DISPLAY_EVENT_COUNTDOWN).icon);
    TEST_ASSERT_EQUAL(TC002_ICON_BCP, overlayState(input, 5000, DISPLAY_EVENT_COUNTDOWN).icon);
    TEST_ASSERT_EQUAL(-1, overlayState(input, 10000, DISPLAY_EVENT_COUNTDOWN).icon);
}

void test_icon_replaces_content() {
    OverlayInput input;
    input.iconActive[TC002_ICON_BATTERY] = true;
    clearFrame(0xFFFF);
    drawOverlay(frame, overlayState(input, 5000, DISPLAY_EVENT_COUNTDOWN));
    TEST_ASSERT_EQUAL_HEX16(0, pixel(0, 0));         // cleared
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, pixel(3, 2));    // top edge of the battery body
    TEST_ASSERT_EQUAL_HEX16(0, pixel(2, 2));         // its rounded corner
    TEST_ASSERT_EQUAL_HEX16(0xF800, pixel(4, 4));    // the last bit of charge
}

static bool frameHasColor(uint16_t color) {
    for (uint16_t p : frame) {
        if (p == color) return true;
    }
    return false;
}

void test_icons_colors() {
    static const struct { int icon; uint16_t colors[2]; } cases[] = {
        {TC002_ICON_BATTERY, {0xFFFF, 0xF800}},  // white battery, red charge and "LOW"
        {TC002_ICON_WIFI, {0xDC60, 0xF800}},     // amber fan, red strike-through and "WiFi"
        {TC002_ICON_BCP, {0xF81F, 0xF81F}},      // magenta plug and socket
    };
    for (const auto& c : cases) {
        OverlayState state;
        state.icon = c.icon;
        clearFrame(0x1234);
        drawOverlay(frame, state);
        TEST_ASSERT_FALSE(frameHasColor(0x1234));  // the whole frame replaced
        TEST_ASSERT_TRUE(frameHasColor(c.colors[0]));
        TEST_ASSERT_TRUE(frameHasColor(c.colors[1]));
    }
}

void test_no_icon_while_message_shown() {
    OverlayInput input;
    input.iconActive[TC002_ICON_WIFI] = true;
    TEST_ASSERT_EQUAL(-1, overlayState(input, 5000, DISPLAY_CONFIG_MESSAGE).icon);
}

// ---- Battery ----

void test_battery_levels() {
    TEST_ASSERT_EQUAL(TC002_BATTERY_UNKNOWN, nextTc002BatteryLevel(TC002_BATTERY_OK, -1));
    TEST_ASSERT_EQUAL(TC002_BATTERY_OK, nextTc002BatteryLevel(TC002_BATTERY_UNKNOWN, 21));
    TEST_ASSERT_EQUAL(TC002_BATTERY_LOW, nextTc002BatteryLevel(TC002_BATTERY_OK, 20));
    TEST_ASSERT_EQUAL(TC002_BATTERY_CRITICAL, nextTc002BatteryLevel(TC002_BATTERY_OK, 10));
    TEST_ASSERT_EQUAL(TC002_BATTERY_CRITICAL, nextTc002BatteryLevel(TC002_BATTERY_UNKNOWN, 3));
}

void test_battery_hysteresis() {
    TEST_ASSERT_EQUAL(TC002_BATTERY_LOW, nextTc002BatteryLevel(TC002_BATTERY_LOW, 22));
    TEST_ASSERT_EQUAL(TC002_BATTERY_OK, nextTc002BatteryLevel(TC002_BATTERY_LOW, 23));
    TEST_ASSERT_EQUAL(TC002_BATTERY_CRITICAL, nextTc002BatteryLevel(TC002_BATTERY_CRITICAL, 12));
    TEST_ASSERT_EQUAL(TC002_BATTERY_LOW, nextTc002BatteryLevel(TC002_BATTERY_CRITICAL, 13));
    TEST_ASSERT_EQUAL(TC002_BATTERY_OK, nextTc002BatteryLevel(TC002_BATTERY_CRITICAL, 80));  // charged
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_nothing_active_draws_nothing);
    RUN_TEST(test_entered_badge_top_left_steady);
    RUN_TEST(test_indicators_stack_and_blink_badge_below);
    RUN_TEST(test_blink_changes_state);
    RUN_TEST(test_icon_cycle_alternates_with_content);
    RUN_TEST(test_icon_replaces_content);
    RUN_TEST(test_icons_colors);
    RUN_TEST(test_no_icon_while_message_shown);
    RUN_TEST(test_battery_levels);
    RUN_TEST(test_battery_hysteresis);
    return UNITY_END();
}
