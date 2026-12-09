// TC002 stock UI: is our app shown and entered (its buttons go to us)? Derived from the stock UI log and the knob
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

// The stock UI of the TC002 has two levels: menus (dots on the right; our app is one of the items there) and the
// apps of a menu; a short knob press switches between them. On the apps level a long knob press (held
// KNOB_LONG_PRESS_MS) enters the shown app and the next one leaves it; from then on −/middle/+ belong to the app.
// On the menu level a long press does nothing. The stock UI logs when our app is shown and hidden, nothing when
// it is entered or the level changes, and hidden + shown again when the app is left. A −/+ press that changes the
// volume did not go to an app. See docs/tc002.md "Buttons and knob".
constexpr unsigned long KNOB_LONG_PRESS_MS = 500;
constexpr unsigned long FOCUS_LOG_DELAY_MS = 300;  // a log line and the long press it belongs to arrive this close
constexpr unsigned long LEAVE_PAIR_MS = 50;        // hidden + shown again this close = the app was left (1 ms seen)

class AppFocus {
public:
    void onOurAppShown(unsigned long nowMs);
    void onOurAppHidden(unsigned long nowMs);
    void onKnobShortPress();
    void onKnobLongPress(unsigned long nowMs);
    void onVolumeLogged();

    bool isShown() const { return shown_; }
    bool isEntered() const { return entered_; }
    bool isMenuLevel() const { return menuLevel_; }

private:
    bool shown_ = false;
    bool entered_ = false;
    bool menuLevel_ = true;  // the stock UI starts there, and our app is a menu level item
    bool hiddenSeen_ = false;
    unsigned long hiddenAt_ = 0;
};
