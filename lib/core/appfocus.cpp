// TC002 stock UI: is our app shown and entered (its buttons go to us)? Derived from the stock UI log and the knob
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "appfocus.h"

void AppFocus::onOurAppShown() {
    shown_ = true;
}

// Switched away, or left (hidden and shown again): not entered either way. When the hide is read after the long
// press that caused it, the press first toggled entered on; this clears it again.
void AppFocus::onOurAppHidden(unsigned long nowMs) {
    shown_ = false;
    entered_ = false;
    hiddenSeen_ = true;
    hiddenAt_ = nowMs;
}

// Toggles entered while our app is shown; a hide logged just before means the press left the app
void AppFocus::onKnobLongPress(unsigned long nowMs) {
    if (hiddenSeen_ && nowMs - hiddenAt_ < FOCUS_LOG_DELAY_MS) {
        entered_ = false;
        return;
    }
    if (shown_) entered_ = !entered_;
}

// −/+ changed the volume: the stock UI kept the buttons (e.g. the long press was on the menu level)
void AppFocus::onVolumeLogged() {
    entered_ = false;
}
