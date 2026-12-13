// Content of the TC002 display (52x16): countdown, event name, round, messages; rendered into a frame
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "screen.h"
#include "frameoutput.h"
#include "f4x6text.h"
#if BCP_FEATURE_EMOJI
#include "f4x6text-emoji.h"
#endif
#include "f7x12.h"
#include "fonts.h"
#include <f4x6.h>
#include <limits.h>
#include <stdio.h>

// RGB565, the same colours as the TC001 (tuning for the TC002 display may follow)
static const uint16_t COLOR_BLACK = 0x0000;
static const uint16_t COLOR_WHITE = 0xFFFF;
static const uint16_t COLOR_RED = 0xF800;
static const uint16_t COLOR_YELLOW = 0xFFE0;
static const uint16_t COLOR_GREEN = 0x0400;          // CRGB::Green (0, 128, 0)
static const uint16_t COLOR_MAGENTA = 0xF81F;
static const uint16_t COLOR_DEEPSKYBLUE = 0x05FF;    // (0, 191, 255)
static const uint16_t COLOR_DARKGRAY = 0x10A2;       // (20, 20, 20)

static const unsigned long SCROLL_STEP_MS = 100;     // as the TC001
static const uint16_t ONCE_RPAD = 8;                 // a text scrolled once must clear behind it, as the TC001
static const int TEXT_BASELINE = 10;                 // 5 px font 1x: rows 5..9
static const int LARGE_TEXT_BASELINE = 11;           // F4x6Text: capitals rows 5..10, accents up to row 2, descenders to 12
static const int COUNTDOWN_BASELINE = 12;            // 12 px high countdown: rows 0..11
static const int ROUND_INDICATOR_Y = 14;             // rows 14..15
static const int ROUND_INDICATOR_ROWS = 2;
static const unsigned long MODE_NAME_MS = 5000;      // a mode name that fits the display is shown this long

// Countdown fonts, the first one allowed for the number of colons whose text fits the width wins: mm:ss in F7x12,
// h:mm:ss in F7x12 with a narrow colon, hh:mm:ss in F4x6 stretched to 1x2 (F3x5 2x with a narrow colon is 54 px)
struct CountdownFont {
    const GFXfont* font;
    uint8_t scaleX, scaleY;
    int maxColons;  // mm:ss has one, h:mm:ss two
};
static const CountdownFont COUNTDOWN_FONTS[] = {
    {&F7x12, 1, 1, 1},
    {&F7x12_NarrowColon, 1, 1, 2},
    {&F3x5_NarrowColon, 2, 2, 2},
    {&F4x6, 1, 2, 2},
    {&F4x6, 1, 1, 2},
};

Tc002Screen::Tc002Screen() : canvas_(FRAME_WIDTH, FRAME_HEIGHT) {
    canvas_.setTextWrap(false);  // a wrapped last character would show in the round indicator rows
}

// ---- Countdown ----

void Tc002Screen::showCountdown(const CountdownDisplay& countdown) {
    scrollingText_.reset();
    countdown_ = countdown;
    countdownDrawnAt_ = 0;
    for (long& remaining : lastRemaining_) {
        remaining = LONG_MIN;  // the first redraw does not beep (start or return in the middle of a round)
    }
    state_ = DISPLAY_EVENT_COUNTDOWN;
}

void Tc002Screen::updateCountdown(const CountdownDisplay& countdown) {
    countdown_ = countdown;
    countdownDrawnAt_ = 0;
}

void Tc002Screen::drawCountdown(time_t now) {
    // threshold signals of every timer, as the TC001 (a chess player may cross a threshold right after the switch)
    for (int i = 0; i < countdown_.count; i++) {
        const CountdownTimer& timer = countdown_.timers[i];
        if (timer.phase == TIMER_READY) {
            lastRemaining_[i] = LONG_MIN;  // starting does not beep
            continue;
        }
        long remaining = timer.remainingAt(now);
        BeepSignal signal = detectThresholdCrossing(lastRemaining_[i], remaining, countdown_.yellowThreshold,
                                                    countdown_.redThreshold);
        lastRemaining_[i] = remaining;
        if (signal != BEEP_NONE) beepRequest = signal;
    }

    int shown = countdown_.active >= 0 ? countdown_.active : 0;
    CountdownView view = formatCountdown(countdown_.timers[shown], now, countdown_.yellowThreshold,
                                         countdown_.redThreshold, now % 2);
    uint16_t color;
    switch (view.color) {
        case COUNTDOWN_YELLOW:  color = COLOR_YELLOW; break;
        case COUNTDOWN_RED:     color = COLOR_RED; break;
        case COUNTDOWN_GREEN:   color = COLOR_GREEN; break;
        case COUNTDOWN_MAGENTA: color = COLOR_MAGENTA; break;
        case COUNTDOWN_BLACK:   color = COLOR_BLACK; break;
        default:                color = COLOR_WHITE; break;
    }

    canvas_.fillScreen(COLOR_BLACK);
    canvas_.setTextColor(color);
    int16_t x1, y1;
    uint16_t w, h;
    int colons = 0;
    for (const char* c = view.text; *c; c++) colons += *c == ':';
    for (const CountdownFont& f : COUNTDOWN_FONTS) {
        if (colons > f.maxColons) continue;
        canvas_.setFont(f.font);
        canvas_.setTextSize(f.scaleX, f.scaleY);
        canvas_.getTextBounds(view.text, 0, COUNTDOWN_BASELINE, &x1, &y1, &w, &h);
        if (w <= FRAME_WIDTH) break;
    }
    int x = (FRAME_WIDTH - (int)w) / 2 - x1;
    // at the top above the round indicator; without one (offline, chess clock) in the middle of the height
    int baseline = COUNTDOWN_BASELINE;
    if (countdown_.numberOfRounds <= 0) baseline += (FRAME_HEIGHT - (int)h) / 2 - y1;
    // chess clock: blue bar at the side of the player on turn, as the TC001; a time touching it moves away
    bool bar = countdown_.count > 1 && countdown_.active >= 0;
    int barX = countdown_.active == 0 ? 0 : FRAME_WIDTH - 1;
    if (bar && barX == 0 && x + x1 <= 0) x = 1 - x1;
    if (bar && barX > 0 && x + x1 + (int)w > barX) x = barX - x1 - (int)w;
    canvas_.setCursor(x, baseline);
    canvas_.print(view.text);
    if (bar) canvas_.drawFastVLine(barX, 0, FRAME_HEIGHT, COLOR_DEEPSKYBLUE);
    canvas_.setTextSize(1);
    if (countdown_.numberOfRounds > 0) {
        drawRoundIndicator(countdown_.currentRound, countdown_.numberOfRounds);
    }
}

void Tc002Screen::drawRoundIndicator(int currentRound, int totalRounds) {
    RoundPixel pixels[FRAME_WIDTH];
    layoutRoundIndicator(currentRound, totalRounds, FRAME_WIDTH, pixels);
    // the offsets of layoutRoundIndicator() are tuned for the 32 px TC001: centre the result here
    int first = FRAME_WIDTH, last = -1;
    for (int x = 0; x < FRAME_WIDTH; x++) {
        if (pixels[x] == ROUND_PIXEL_OFF) continue;
        if (first == FRAME_WIDTH) first = x;
        last = x;
    }
    int shift = (FRAME_WIDTH - (last - first + 1)) / 2 - first;
    for (int x = first; x <= last; x++) {
        if (pixels[x] == ROUND_PIXEL_OFF) continue;
        uint16_t color = pixels[x] == ROUND_PIXEL_ACTIVE ? COLOR_DEEPSKYBLUE : COLOR_DARKGRAY;
        canvas_.drawFastVLine(x + shift, ROUND_INDICATOR_Y, ROUND_INDICATOR_ROWS, color);
    }
}

// ---- Texts ----

void Tc002Screen::startScrolling(const char* text, uint16_t color, bool loop, bool large) {
    canvas_.fillScreen(COLOR_BLACK);
    const int16_t baseline = large ? LARGE_TEXT_BASELINE : TEXT_BASELINE;
    const UTF8_32BitFont* font = large ? &F4x6Text[0] : &F3x5[0];
    const uint16_t rpad = loop ? DEFAULT_RPAD : ONCE_RPAD;
#if BCP_FEATURE_EMOJI
    if (large) {   // emoji are drawn for F4x6Text only (event names)
        scrollingText_.reset(new ScrollingText(&canvas_, text, 0, baseline, font, &F4x6TextEmoji, color,
                                               FRAME_WIDTH, rpad, loop));
    } else
#endif
    {
        scrollingText_.reset(new ScrollingText(&canvas_, text, 0, baseline, font, true, color,
                                               FRAME_WIDTH, rpad, loop));
    }
    scrollStepAt_ = 0;
    changed_ = true;
}

void Tc002Screen::showEventName(const String& name) {
    state_ = DISPLAY_EVENT_NAME;
    startScrolling(name.c_str(), COLOR_WHITE, true, true);  // F4x6Text: readable from a distance
}

void Tc002Screen::showMessage(const char* text, uint16_t color, DisplayState state) {
    state_ = state;
    startScrolling(text, color);
}

void Tc002Screen::showConfigPage(const char* msg, const std::string& url) {
    std::string address = "Config page " + url;
    if (msg != nullptr && msg[0] != '\0') {
        state_ = DISPLAY_CONFIG_REQUIRED;
        startScrolling(msg, COLOR_RED, true);
        scrollingText_->append(address.c_str(), COLOR_WHITE, true, FRAME_WIDTH);  // loops from here
    } else {
        state_ = DISPLAY_CONFIG_MESSAGE;
        startScrolling(address.c_str(), COLOR_WHITE, false);
    }
}

void Tc002Screen::showEventRound(int round) {
    scrollingText_.reset();
    state_ = DISPLAY_EVENT_ROUND;
    char text[20];
    snprintf(text, sizeof(text), "Round %d", round);
    canvas_.fillScreen(COLOR_BLACK);
    canvas_.setFont(&F4x6Text[0]);  // as the event name
    canvas_.setTextSize(1);
    canvas_.setTextColor(COLOR_WHITE);
    int16_t x1, y1;
    uint16_t w, h;
    canvas_.getTextBounds(text, 0, LARGE_TEXT_BASELINE, &x1, &y1, &w, &h);
    canvas_.setCursor((FRAME_WIDTH - (int)w) / 2 - x1, LARGE_TEXT_BASELINE);
    canvas_.print(text);
    changed_ = true;
}

void Tc002Screen::showModeName(const char* name, unsigned long nowMs) {
    state_ = DISPLAY_MODE_NAME;
    scrollingText_.reset();
    canvas_.fillScreen(COLOR_BLACK);
    canvas_.setFont(&F3x5[0]);
    canvas_.setTextSize(1);
    int16_t x1, y1;
    uint16_t w, h;
    canvas_.getTextBounds(name, 0, TEXT_BASELINE, &x1, &y1, &w, &h);
    if (w > FRAME_WIDTH) {
        startScrolling(name, COLOR_WHITE, false);  // scrolled once, then redrawRequested
        return;
    }
    canvas_.setTextColor(COLOR_WHITE);
    canvas_.setCursor((FRAME_WIDTH - (int)w) / 2 - x1, TEXT_BASELINE);
    canvas_.print(name);
    modeNameUntil_ = nowMs + MODE_NAME_MS;
    modeNameShown_ = true;
    changed_ = true;
}

void Tc002Screen::finishMessage() {
    if (!isMessageShown(state_)) return;
    scrollingText_.reset();
    modeNameShown_ = false;
    redrawRequested = true;
}

// ---- Animation ----

bool Tc002Screen::tick(unsigned long nowMs, time_t now) {
    if (modeNameShown_ && state_ == DISPLAY_MODE_NAME && (long)(nowMs - modeNameUntil_) >= 0) finishMessage();
    if (state_ == DISPLAY_EVENT_COUNTDOWN && now != countdownDrawnAt_) {
        countdownDrawnAt_ = now;
        drawCountdown(now);
        changed_ = true;
    }
    if (scrollingText_ && scrollingText_->isActive && (scrollStepAt_ == 0 || nowMs - scrollStepAt_ >= SCROLL_STEP_MS)) {
        scrollStepAt_ = scrollStepAt_ == 0 ? nowMs : scrollStepAt_ + SCROLL_STEP_MS;
        scrollingText_->step(true);
        changed_ = true;
        if (!scrollingText_->isActive && isMessageShown(state_)) {
            scrollingText_.reset();  // scrolled once: the content is drawn again
            redrawRequested = true;
        }
    }
    bool changed = changed_;
    changed_ = false;
    return changed;
}
