// Status overlay of the TC002 display: indicators in the top left column and alert icons, as the TC001
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "overlay.h"

#include <statusalert.h>
#include "frameoutput.h"

// RGB565, as the TC001 (amber differs)
static const uint16_t COLOR_RED = 0xF800;
static const uint16_t COLOR_WHITE = 0xFFFF;
static const uint16_t COLOR_AMBER = 0xDC60;    // (224, 140, 0): further from red on the panel than the TC001 one
static const uint16_t COLOR_MAGENTA = 0xF81F;
static const uint16_t COLOR_ENTERED = 0x0300;  // dim green (0, 96, 0)

// Alert icons in the full resolution, one character per pixel:
// '.' off, W white, R red, A amber, M magenta
static const char batteryIcon[] =  // empty battery, the last bit of charge red, "LOW"
    "...................................................."
    "...................................................."
    "...WWWWWWWWWWWWWWWWWWWWWW..........................."
    "..W......................W.........................."
    "..W.RRR..................W.........................."
    "..W.RRR..................WWW...R......RRR..R...R...."
    "..W.RRR..................WWW...R.....R...R.R...R...."
    "..W.RRR..................WWW...R.....R...R.R...R...."
    "..W.RRR..................WWW...R.....R...R.R.R.R...."
    "..W.RRR..................WWW...R.....R...R.R.R.R...."
    "..W.RRR..................WWW...R.....R...R.RR.RR...."
    "..W.RRR..................W.....RRRRR..RRR..R...R...."
    "..W......................W.........................."
    "...WWWWWWWWWWWWWWWWWWWWWW..........................."
    "...................................................."
    "....................................................";
static_assert(sizeof(batteryIcon) == FRAME_WIDTH * FRAME_HEIGHT + 1, "batteryIcon: 52x16");
static const char wifiIcon[] =  // WiFi fan struck through, "WiFi"
    "...................................................."
    "......................RR............................"
    ".....................RR............................."
    "............AAAAA..RRR.............................."
    "..........AA.....ARR................................"
    "........AA.......RRAA........R...R.R.RRRR.R........."
    ".......A....AAARRR...A.......R...R...R.............."
    "......A...AA..RR.AA...A......R...R.R.R....R........."
    ".........A...RR....A.........R.R.R.R.RRR..R........."
    "...........RRRAA.............R.R.R.R.R....R........."
    "..........RRA...A............RR.RR.R.R....R........."
    ".........RR..................R...R.R.R....R........."
    ".......RRR...AAA...................................."
    "......RR.....AAA...................................."
    ".....RR............................................."
    "....................................................";
static_assert(sizeof(wifiIcon) == FRAME_WIDTH * FRAME_HEIGHT + 1, "wifiIcon: 52x16");
static const char bcpIcon[] =  // unplugged plug and socket
    "...................................................."
    "...................................................."
    "...............................MMMMMM..............."
    ".............MMMMMM...........MMMMMMMM.............."
    "............MMMMMMMM..........MMMMMMMM.............."
    "............MMMMMMMMMMMMM........MMMMM.............."
    "............MMMMMMMMMMMMM........MMMMM.............."
    "...MMMMMMMMMMMMMMMMM..........MMMMMMMMMMMMMMMMMMM..."
    "...MMMMMMMMMMMMMMMMM..........MMMMMMMMMMMMMMMMMMM..."
    "............MMMMMMMMMMMMM........MMMMM.............."
    "............MMMMMMMMMMMMM........MMMMM.............."
    "............MMMMMMMM..........MMMMMMMM.............."
    ".............MMMMMM...........MMMMMMMM.............."
    "...............................MMMMMM..............."
    "...................................................."
    "....................................................";
static_assert(sizeof(bcpIcon) == FRAME_WIDTH * FRAME_HEIGHT + 1, "bcpIcon: 52x16");

// ---- State ----

OverlayState overlayState(const OverlayInput& input, unsigned long ms, DisplayState displayState) {
    OverlayState state;
    int icons[TC002_ICON_COUNT];
    int iconCount = 0;
    for (int i = 0; i < TC002_ICON_COUNT; i++) {
        if (input.iconActive[i]) icons[iconCount++] = i;
    }
    int phase = alertCyclePhase(iconCount, ms, displayState);
    if (phase > 0) {
        state.icon = icons[phase - 1];
        return state;
    }
    bool lit = (ms / TC002_INDICATOR_BLINK_MS) % 2 == 0;
    for (int i = 0; i < TC002_INDICATOR_COUNT; i++) {
        if (!input.indicatorActive[i]) continue;
        state.indicatorRows++;
        if (lit) state.indicators |= 1 << i;
    }
    state.entered = input.entered;
    return state;
}

// ---- Drawing ----

static void drawIcon(uint16_t* frame, const char* icon) {
    for (int i = 0; i < FRAME_WIDTH * FRAME_HEIGHT; i++) {
        switch (icon[i]) {
            case 'W': frame[i] = COLOR_WHITE; break;
            case 'R': frame[i] = COLOR_RED; break;
            case 'A': frame[i] = COLOR_AMBER; break;
            case 'M': frame[i] = COLOR_MAGENTA; break;
            default:  frame[i] = 0; break;
        }
    }
}

void drawOverlay(uint16_t* frame, const OverlayState& state) {
    if (state.icon >= 0) {
        static const char* const icons[TC002_ICON_COUNT] = {batteryIcon, wifiIcon, bcpIcon};
        drawIcon(frame, icons[state.icon]);
        return;
    }
    static const uint16_t indicatorColors[TC002_INDICATOR_COUNT] = {COLOR_RED, COLOR_AMBER, COLOR_MAGENTA};
    int y = 0;
    for (int i = 0; i < TC002_INDICATOR_COUNT; i++) {
        if (state.indicators & (1 << i)) frame[y++ * FRAME_WIDTH] = indicatorColors[i];
    }
    if (state.entered) frame[state.indicatorRows * FRAME_WIDTH] = COLOR_ENTERED;
}

// ---- Battery ----

Tc002BatteryLevel nextTc002BatteryLevel(Tc002BatteryLevel current, int percent) {
    if (percent < 0) return TC002_BATTERY_UNKNOWN;
    Tc002BatteryLevel level = percent <= TC002_BATTERY_CRITICAL_PERCENT ? TC002_BATTERY_CRITICAL
                            : percent <= TC002_BATTERY_LOW_PERCENT      ? TC002_BATTERY_LOW
                                                                        : TC002_BATTERY_OK;
    if (current == TC002_BATTERY_UNKNOWN || level >= current) return level;  // worse (or the same) at once
    // better: only with the hysteresis above the threshold of the current level
    int threshold = current == TC002_BATTERY_CRITICAL ? TC002_BATTERY_CRITICAL_PERCENT : TC002_BATTERY_LOW_PERCENT;
    if (percent <= threshold + TC002_BATTERY_HYSTERESIS) return current;
    return level;
}
