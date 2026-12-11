// Status overlay of the TC002 display: indicators in the top left column and alert icons, as the TC001
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "overlay.h"

#include <string.h>
#include <statusalert.h>
#include "frameoutput.h"

// RGB565, as the TC001
static const uint16_t COLOR_RED = 0xF800;
static const uint16_t COLOR_AMBER = 0xFC60;    // (255, 140, 0)
static const uint16_t COLOR_MAGENTA = 0xF81F;
static const uint16_t COLOR_ENTERED = 0x0300;  // dim green (0, 96, 0)

// The icons of the TC001, drawn twice as large
static const uint8_t batteryIcon[] = {  // 15x7, empty battery with "LoW"
    0x7F, 0xFE,  // .##############
    0x40, 0x02,  // .#............#
    0xD1, 0x2A,  // ##.#...#..#.#.#
    0xD2, 0xBA,  // ##.#..#.#.###.#
    0xD9, 0x3A,  // ##.##..#..###.#
    0x40, 0x02,  // .#............#
    0x7F, 0xFE   // .##############
};
static const uint8_t wifiIcon[] = {  // 8x7
    0x3C,  // ..####..
    0x42,  // .#....#.
    0x18,  // ...##...
    0x24,  // ..#..#..
    0x00,  // ........
    0x18,  // ...##...
    0x18   // ...##...
};
static const uint8_t wifiOffText[] = {  // 25x8, drawn over wifiIcon: strike-through and "Wi-Fi"
    0x01, 0x00, 0x00, 0x00,  // .......#.................
    0x02, 0x00, 0x00, 0x00,  // ......#..................
    0x04, 0x55, 0x0E, 0x80,  // .....#...#.#.#.#....###.#
    0x08, 0x54, 0x08, 0x00,  // ....#....#.#.#......#....
    0x10, 0x55, 0x6C, 0x80,  // ...#.....#.#.#.#.##.##..#
    0x20, 0x55, 0x08, 0x80,  // ..#......#.#.#.#....#...#
    0x40, 0x29, 0x08, 0x80,  // .#........#.#..#....#...#
    0x80, 0x00, 0x00, 0x00   // #........................
};
static const uint8_t bcpIcon[] = {  // 24x5, unplugged plug and socket
    0x0F, 0x03, 0xC0,  // ....####......####......
    0x0F, 0xE1, 0xC0,  // ....#######....###......
    0xFF, 0x03, 0xFF,  // ########......##########
    0x0F, 0xE1, 0xC0,  // ....#######....###......
    0x0F, 0x03, 0xC0   // ....####......####......
};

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

static void drawBitmap2x(uint16_t* frame, int x, int y, const uint8_t* bitmap, int w, int h, uint16_t color) {
    int bytesPerRow = (w + 7) / 8;
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            if (!(bitmap[row * bytesPerRow + col / 8] & (0x80 >> (col % 8)))) continue;
            for (int dy = 0; dy < 2; dy++) {
                for (int dx = 0; dx < 2; dx++) {
                    int px = x + 2 * col + dx, py = y + 2 * row + dy;
                    if (px >= 0 && px < FRAME_WIDTH && py >= 0 && py < FRAME_HEIGHT) frame[py * FRAME_WIDTH + px] = color;
                }
            }
        }
    }
}

void drawOverlay(uint16_t* frame, const OverlayState& state) {
    if (state.icon >= 0) {
        memset(frame, 0, FRAME_WIDTH * FRAME_HEIGHT * sizeof(uint16_t));
        switch (state.icon) {
            case TC002_ICON_BATTERY:  // 30x14
                drawBitmap2x(frame, 11, 1, batteryIcon, 15, 7, COLOR_RED);
                break;
            case TC002_ICON_WIFI:  // 50x16
                drawBitmap2x(frame, 1, 2, wifiIcon, 8, 7, COLOR_AMBER);
                drawBitmap2x(frame, 1, 0, wifiOffText, 25, 8, COLOR_RED);
                break;
            case TC002_ICON_BCP:  // 48x10
                drawBitmap2x(frame, 2, 3, bcpIcon, 24, 5, COLOR_MAGENTA);
                break;
        }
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
