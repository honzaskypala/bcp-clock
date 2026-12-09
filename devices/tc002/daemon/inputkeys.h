// Buttons of the TC002 read from the Linux input device, next to the stock UI (which reads it too)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

enum Tc002Key {
    TC002_KEY_KNOB,    // knob push (KEY_UP)
    TC002_KEY_MINUS,   // − (KEY_DOWN), the left button
    TC002_KEY_MIDDLE,  // middle button (KEY_LEFT)
    TC002_KEY_PLUS,    // + (KEY_RIGHT), the right button
    TC002_KEY_COUNT
};

class Tc002Keys {
public:
    Tc002Keys();
    ~Tc002Keys();

    // Reads the pending events without blocking; then isPressed() gives the current levels
    void update();
    bool isPressed(Tc002Key key) const { return pressed_[key]; }
    bool isAvailable() const { return fd_ >= 0; }  // false without the device (e.g. on a computer)

private:
    int fd_ = -1;
    bool pressed_[TC002_KEY_COUNT] = {};
};
