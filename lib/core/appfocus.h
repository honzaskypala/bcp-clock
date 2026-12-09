// TC002 stock UI: is our app shown and entered (its buttons go to us)? Derived from the stock UI log and the knob
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

// The stock UI of the TC002 enters the shown app on a long knob press (held KNOB_LONG_PRESS_MS) and leaves it on
// the next one; from then on −/middle/+ belong to the app. It logs when our app is shown and hidden, nothing when
// it is entered, and hidden + shown again when it is left. A −/+ press that changes the volume did not go to an
// app. See docs/tc002.md "Buttons and knob".
constexpr unsigned long KNOB_LONG_PRESS_MS = 500;
constexpr unsigned long FOCUS_LOG_DELAY_MS = 300;  // a log line and the long press it belongs to arrive this close

class AppFocus {
public:
    void onOurAppShown();
    void onOurAppHidden(unsigned long nowMs);
    void onKnobLongPress(unsigned long nowMs);
    void onVolumeLogged();

    bool isShown() const { return shown_; }
    bool isEntered() const { return entered_; }

private:
    bool shown_ = false;
    bool entered_ = false;
    bool hiddenSeen_ = false;
    unsigned long hiddenAt_ = 0;
};
