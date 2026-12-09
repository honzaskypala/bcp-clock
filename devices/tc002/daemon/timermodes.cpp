// Offline countdown and chess clock of the TC002 daemon: the TC001 modes (lib/core) without a display of their own
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "timermodes.h"

#include <config.h>
#include <time.h>

// The same keys and data as the TC001 (devices/tc001/src/offlinemode.cpp, chessmode.cpp)
static const char* OFFLINE_STATE_KEY = "offline";
static const char* CHESS_STATE_KEY = "chess";

// ---- Offline ----

void OfflineTimerMode::enter() {
    if (loaded_) return;
    // the countdown of the last run, also if it kept running while the clock was off
    if (!Config.loadState(OFFLINE_STATE_KEY, &timer_, sizeof(timer_))) timer_.reset(Config.offlineLength());
    loaded_ = true;
}

CountdownDisplay OfflineTimerMode::countdown() const {
    CountdownDisplay c;
    c.timers[0] = timer_.timer(Config.offlineLength());
    c.yellowThreshold = Config.yellowThreshold();
    c.redThreshold = Config.redThreshold();
    return c;
}

bool OfflineTimerMode::onButton(ButtonEvent event) {
    if (handleOfflineButton(timer_, event, Config.offlineLength(), time(nullptr)) != TIMER_CHANGED) return false;
    Config.saveState(OFFLINE_STATE_KEY, &timer_, sizeof(timer_));
    return true;
}

void OfflineTimerMode::onConfigUpdated() {
    if (timer_.state == MANUAL_READY && timer_.remaining != Config.offlineLength()) {
        timer_.reset(Config.offlineLength());  // a running or paused countdown keeps its length
        Config.saveState(OFFLINE_STATE_KEY, &timer_, sizeof(timer_));
    }
}

// ---- Chess clock ----

static long playerLength() {
    return Config.chessLength() / 2;
}

void ChessTimerMode::enter() {
    if (loaded_) return;
    if (!Config.loadState(CHESS_STATE_KEY, &clock_, sizeof(clock_))) clock_.reset(playerLength());
    loaded_ = true;
}

CountdownDisplay ChessTimerMode::countdown() const {
    return chessCountdown(clock_, playerLength(), Config.yellowThreshold(), Config.redThreshold());
}

bool ChessTimerMode::onButton(ButtonEvent event) {
    if (handleChessButton(clock_, event, playerLength(), time(nullptr)) != TIMER_CHANGED) return false;
    Config.saveState(CHESS_STATE_KEY, &clock_, sizeof(clock_));
    return true;
}

void ChessTimerMode::onConfigUpdated() {
    if (clock_.isReset() && clock_.players[0].remaining != playerLength()) {
        clock_.reset(playerLength());  // a game in progress keeps its times
        Config.saveState(CHESS_STATE_KEY, &clock_, sizeof(clock_));
    }
}
