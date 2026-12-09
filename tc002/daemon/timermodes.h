// Offline countdown and chess clock of the TC002 daemon: the TC001 modes (lib/core) without a display of their own
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <buttons.h>
#include <chessclock.h>
#include <countdown.h>
#include <manualtimer.h>
#include <modeid.h>

// A mode with a button controlled countdown; its state is saved in the settings at every change, so it runs on
// while the clock is off or in another mode. The short middle press never switches the mode here (the knob does).
class TimerMode {
public:
    virtual ~TimerMode() {}
    virtual ModeId id() const = 0;
    virtual const char* name() const = 0;   // shown after switching
    virtual void enter() = 0;               // loads the saved state the first time
    virtual CountdownDisplay countdown() const = 0;
    virtual bool onButton(ButtonEvent event) = 0;  // Left (−), Right (+), short middle; true if it changed
    virtual void onConfigUpdated() = 0;     // a new length applies to a countdown not started yet
};

class OfflineTimerMode : public TimerMode {
public:
    ModeId id() const override { return MODE_OFFLINE; }
    const char* name() const override { return "Offline"; }
    void enter() override;
    CountdownDisplay countdown() const override;
    bool onButton(ButtonEvent event) override;
    void onConfigUpdated() override;

private:
    bool loaded_ = false;
    ManualTimer timer_;
};

class ChessTimerMode : public TimerMode {
public:
    ModeId id() const override { return MODE_CHESS; }
    const char* name() const override { return "Chess clock"; }
    void enter() override;
    CountdownDisplay countdown() const override;
    bool onButton(ButtonEvent event) override;
    void onConfigUpdated() override;

private:
    bool loaded_ = false;
    ChessClock clock_;
};
