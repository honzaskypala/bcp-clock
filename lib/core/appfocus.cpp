// TC002 stock UI: is our app shown and entered (its buttons go to us)? Derived from the stock UI log and the knob
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "appfocus.h"

// Shown again right after hidden: the app was left and the apps level is back. Otherwise it came on the display
// by turning the knob on the menu level (or at the start of the daemon).
void AppFocus::onOurAppShown(unsigned long nowMs) {
    shown_ = true;
    menuLevel_ = !(hiddenSeen_ && nowMs - hiddenAt_ < LEAVE_PAIR_MS);
}

// Switched away, or left (hidden and shown again): not entered either way. When the hide is read after the long
// press that caused it, the press first toggled entered on; this clears it again.
void AppFocus::onOurAppHidden(unsigned long nowMs) {
    shown_ = false;
    entered_ = false;
    hiddenSeen_ = true;
    hiddenAt_ = nowMs;
}

// Outside an app: the stock UI switches between the menu level and the apps level
void AppFocus::onKnobShortPress() {
    if (shown_ && !entered_) menuLevel_ = !menuLevel_;
}

// Enters our app on the apps level, leaves it when entered; a hide logged just before means the press left it
void AppFocus::onKnobLongPress(unsigned long nowMs) {
    if (hiddenSeen_ && nowMs - hiddenAt_ < FOCUS_LOG_DELAY_MS) {
        entered_ = false;
        return;
    }
    if (!shown_) return;
    if (entered_) {
        entered_ = false;
    } else if (!menuLevel_) {
        entered_ = true;
    }
}

// −/+ changed the volume: the stock UI kept the buttons
void AppFocus::onVolumeLogged() {
    entered_ = false;
}
