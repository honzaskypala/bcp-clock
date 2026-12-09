// Buttons of the TC002 read from the Linux input device, next to the stock UI (which reads it too)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

// The knob push of the TC002 (KEY_UP of "soc:gpio_keys_1"); left = KEY_DOWN, right = KEY_RIGHT are not used
class KnobButton {
public:
    KnobButton();
    ~KnobButton();

    // Current level; reads the pending events without blocking. Always false without the device (e.g. on a
    // computer)
    bool isPressed();
    bool isAvailable() const { return fd_ >= 0; }

private:
    int fd_ = -1;
    bool pressed_ = false;
};
