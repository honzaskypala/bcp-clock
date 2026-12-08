// Content of the TC002 display (52x16): countdown, event name, round, messages; rendered into a frame
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <memory>
#include <time.h>
#include <Arduino.h>
#include <countdown.h>
#include <displaystate.h>
#include <scrolling_text.h>
#include <utf8canvas16.h>

class Tc002Screen {
public:
    Tc002Screen();

    // A new countdown, redrawn every second by tick()
    void showCountdown(const CountdownDisplay& countdown);
    // New data of the countdown shown (refresh, pause)
    void updateCountdown(const CountdownDisplay& countdown);
    void showEventName(const String& name);   // scrolled in a loop
    void showEventRound(int round);           // "Round N"
    void showMessage(const char* text, uint16_t color, DisplayState state);  // scrolled in a loop

    DisplayState state() const { return state_; }

    // Advances the scrolling text and redraws the countdown every second; true if the frame changed
    bool tick(unsigned long nowMs, time_t now);
    // FRAME_WIDTH x FRAME_HEIGHT RGB565 pixels, row by row
    const uint16_t* frame() { return canvas_.getBuffer(); }

private:
    UTF8canvas16 canvas_;
    DisplayState state_ = DISPLAY_BOOT;
    bool changed_ = false;

    CountdownDisplay countdown_;
    time_t countdownDrawnAt_ = 0;  // 0 = redraw at the next tick
    void drawCountdown(time_t now);
    void drawRoundIndicator(int currentRound, int totalRounds);

    std::unique_ptr<ScrollingText> scrollingText_;
    unsigned long scrollStepAt_ = 0;  // millis() of the last scroll step, 0 = step now
    void startScrolling(const char* text, uint16_t color);
};
