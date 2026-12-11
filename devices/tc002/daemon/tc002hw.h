// Hw of the Ulanzi TC002 (52x16): Tc002Screen pushed to the display firmware, the buttons of the clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <atomic>
#include <deque>
#include <mutex>
#include <pthread.h>
#include <string>
#include <hw.h>
#include "frameoutput.h"
#include "overlay.h"
#include "screen.h"
#include "uiservice.h"

// First IPv4 address that is not loopback, empty without a network
std::string localIp();
// Address of the config page: local IP address and the port of the config server
std::string configPageUrl();

// A display thread (as the handleEvents task of the TC001) advances the screen, pushes changed frames and polls
// the buttons, so the modes may block (BCP refresh) in the main thread. The buttons count only while the user has
// entered our app in the stock UI (AppFocus); there a short knob press gives BUTTON_MODE.
class Tc002Hw : public Hw {
public:
    explicit Tc002Hw(FrameOutput& output) : output_(output) {}
    ~Tc002Hw() { stop(); }

    bool start();  // starts the display thread
    void stop();

    void showSplashScreen(bool showProgress = true) override;
    // WiFi belongs to the display firmware: only reports the connection
    bool ensureConnection(bool required, bool abortable) override { return isConnected(); }
    bool isConnected() override { return !localIp().empty(); }

    ButtonEvent nextButtonEvent() override;

    void displayEventName(const CBCPEvent& event) override;
    void displayEventRound(const CBCPEvent& event) override;
    void displayCountdown(const CountdownDisplay& countdown) override;
    void updateCountdown(const CountdownDisplay& countdown) override;

    void showModeName(const char *name) override;
    void showConfigServerMsg(const char *msg) override;
    void showConfigServerAddress() override;

    // Connection problem after a data refresh: blinking indicator, icon if showIcon (as the TC001)
    void setConnectionAlert(ConnectionProblem problem, bool showIcon) override;
    void reboot() override;  // after repeated connection failures: only logged, see tc002hw.cpp

private:
    FrameOutput& output_;
    Tc002Screen screen_;           // guarded by mutex_
    std::mutex mutex_;
    std::deque<ButtonEvent> buttons_;  // guarded by mutex_
    OverlayInput overlayInput_;        // guarded by mutex_
    pthread_t thread_;
    bool running_ = false;
    std::atomic<bool> stopRequested_{false};

    // Threshold signals, as the buzzer of the TC001 but with the stock alarm sound; display thread only
    Tc002UiService ui_;
    BeepSignal beepSignal_ = BEEP_NONE;  // signal being played
    unsigned long beepStartMs_ = 0;
    bool beepOn_ = false;
    void startBeep(BeepSignal signal, unsigned long nowMs);
    void stepBeep(unsigned long nowMs);

    void syncState();  // Hw::displayState and Hw::redrawRequested from the screen; with mutex_ held
    void run();
    static void* runThread(void* self);
};
