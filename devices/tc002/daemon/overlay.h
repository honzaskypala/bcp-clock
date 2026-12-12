// Status overlay of the TC002 display: indicators in the top left column and alert icons, as the TC001
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stdint.h>
#include <displaystate.h>

enum Tc002Indicator { TC002_INDICATOR_LOW_BATTERY, TC002_INDICATOR_WIFI, TC002_INDICATOR_BCP, TC002_INDICATOR_COUNT };
enum Tc002AlertIcon { TC002_ICON_BATTERY, TC002_ICON_WIFI, TC002_ICON_BCP, TC002_ICON_COUNT };

struct OverlayInput {
    bool indicatorActive[TC002_INDICATOR_COUNT] = {};
    bool iconActive[TC002_ICON_COUNT] = {};
    bool entered = false;  // the user has entered our app in the stock UI
};

// What the overlay shows at a moment; frames are redrawn when it changes
struct OverlayState {
    int icon = -1;            // Tc002AlertIcon shown instead of the content, -1 = the content
    uint8_t indicators = 0;   // bit mask of the indicators lit now (they blink)
    int indicatorRows = 0;    // indicators active, lit or not: the entered badge sits below them
    bool entered = false;

    bool operator==(const OverlayState& o) const {
        return icon == o.icon && indicators == o.indicators && indicatorRows == o.indicatorRows && entered == o.entered;
    }
    bool operator!=(const OverlayState& o) const { return !(*this == o); }
};

constexpr unsigned long TC002_INDICATOR_BLINK_MS = 1000;  // on this long, then off this long, as the TC001

// The icon cycle of the TC001 (lib/core/statusalert), indicators blinking, the entered badge steady
OverlayState overlayState(const OverlayInput& input, unsigned long ms, DisplayState state);

// Draws the overlay over a frame of FRAME_WIDTH x FRAME_HEIGHT RGB565 pixels
void drawOverlay(uint16_t* frame, const OverlayState& state);

// ---- Battery ----

// Thresholds in percent as reported by the stock UI, calibrated by one discharge at full brightness with a white
// countdown (2026-12-12): 86 % when full, switched off after 5 h 19 min; the last 30 % drain much faster.
constexpr int TC002_BATTERY_LOW_PERCENT = 28;       // at or below: blinking indicator (~30 min left)
constexpr int TC002_BATTERY_CRITICAL_PERCENT = 16;  // at or below: battery icon in the cycle (~10 min left)
constexpr int TC002_BATTERY_HYSTERESIS = 2;         // a level is left only this much above its threshold

enum Tc002BatteryLevel { TC002_BATTERY_UNKNOWN, TC002_BATTERY_OK, TC002_BATTERY_LOW, TC002_BATTERY_CRITICAL };

// Level after a new reading (percent -1 = unknown): a worse level applies at once, a better one with the hysteresis
Tc002BatteryLevel nextTc002BatteryLevel(Tc002BatteryLevel current, int percent);
