// Content of the TC002 display (52x16): countdown, event name, round, messages; rendered into a frame
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <limits.h>
#include <memory>
#include <string>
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
    void showEventName(const String& name);   // scrolled in a loop, F4x6Text
    void showEventRound(int round);           // "Round N", F4x6Text
    void showMessage(const char* text, uint16_t color, DisplayState state);  // scrolled in a loop
    // Config page address, as the TC001: with msg (red, once) the address loops (DISPLAY_CONFIG_REQUIRED),
    // without it the address scrolls once (DISPLAY_CONFIG_MESSAGE) and then redrawRequested is set
    void showConfigPage(const char* msg, const std::string& url);
    // Mode switched: its name for 5 s, or scrolled once when too long; then redrawRequested is set
    void showModeName(const char* name, unsigned long nowMs);
    // Ends a mode name or the config page address scrolled once now (a button was pressed)
    void finishMessage();

    // A message shown once finished: the content is to be drawn again (as Hw::redrawRequested)
    bool redrawRequested = false;
    // A timer crossed a threshold: the signal to play, BEEP_NONE once taken
    BeepSignal beepRequest = BEEP_NONE;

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
    long lastRemaining_[MAX_COUNTDOWN_TIMERS] = {LONG_MIN, LONG_MIN};  // remaining seconds at the last redraw, LONG_MIN = no signal
    void drawCountdown(time_t now);
    void drawRoundIndicator(int currentRound, int totalRounds);

    std::unique_ptr<ScrollingText> scrollingText_;
    unsigned long scrollStepAt_ = 0;
    bool modeNameShown_ = false;      // a static mode name, ended at modeNameUntil_
    unsigned long modeNameUntil_ = 0;  // millis() of the last scroll step, 0 = step now
    // large: F4x6Text (event name), else F3x5 (messages)
    void startScrolling(const char* text, uint16_t color, bool loop = true, bool large = false);
};
