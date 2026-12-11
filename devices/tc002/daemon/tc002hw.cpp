// Hw of the Ulanzi TC002 (52x16): Tc002Screen pushed to the display firmware, the buttons of the clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "tc002hw.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>
#include <Arduino.h>
#include <WebServer.h>
#include <appfocus.h>
#include <bcpevent.h>
#include <config.h>
#include "inputkeys.h"
#include "logline.h"
#include "overlay.h"
#include "stocklog.h"

static const unsigned long TICK_MS = 10;  // as handleEvents of the TC001: buttons sampled every 10 ms
static const unsigned long BATTERY_READ_INTERVAL_MS = 10000;

std::string localIp() {
    std::string ip;
    struct ifaddrs* addrs = nullptr;
    if (getifaddrs(&addrs) == 0) {
        for (struct ifaddrs* a = addrs; a; a = a->ifa_next) {
            if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
            char text[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &reinterpret_cast<struct sockaddr_in*>(a->ifa_addr)->sin_addr, text, sizeof(text));
            if (strncmp(text, "127.", 4) != 0) {
                ip = text;
                break;
            }
        }
        freeifaddrs(addrs);
    }
    return ip;
}

std::string configPageUrl() {
    std::string ip = localIp();
    return "http://" + (ip.empty() ? std::string("127.0.0.1") : ip) + ":" + std::to_string(WebServer::port80Replacement);
}

// ---- Display thread ----

bool Tc002Hw::start() {
    stopRequested_ = false;
    running_ = pthread_create(&thread_, nullptr, runThread, this) == 0;
    return running_;
}

void Tc002Hw::stop() {
    if (!running_) return;
    stopRequested_ = true;
    pthread_join(thread_, nullptr);
    running_ = false;
}

void* Tc002Hw::runThread(void* self) {
    static_cast<Tc002Hw*>(self)->run();
    return nullptr;
}

void Tc002Hw::syncState() {
    displayState = screen_.state();
    if (screen_.redrawRequested) {
        screen_.redrawRequested = false;
        redrawRequested = true;
    }
}

void Tc002Hw::run() {
    Tc002Keys keys;
    keys.update();
    if (!keys.isAvailable()) logLine("no buttons (input device not found)");
    StockLog stockLog("bcp");
    AppFocus focus;
    PressDetector knobPress(keys.isPressed(TC002_KEY_KNOB), KNOB_LONG_PRESS_MS);
    PressDetector minusPress(keys.isPressed(TC002_KEY_MINUS));
    PressDetector middlePress(keys.isPressed(TC002_KEY_MIDDLE));  // long = MID_LONG_PRESS_MS, as the TC001
    PressDetector plusPress(keys.isPressed(TC002_KEY_PLUS));
    uint16_t frame[FRAME_WIDTH * FRAME_HEIGHT];
    OverlayState shownOverlay;
    unsigned long batteryReadAt = 0;
    bool batteryLogged = false;
    Tc002BatteryLevel battery = TC002_BATTERY_UNKNOWN;
    while (!stopRequested_) {
        // ---- Buttons ----
        unsigned long now = millis();
        bool wasEntered = focus.isEntered();
        bool wasShown = focus.isShown();
        for (StockLogEvent e = stockLog.next(); e != STOCK_LOG_NONE; e = stockLog.next()) {
            if (e == STOCK_LOG_APP_SHOWN) focus.onOurAppShown(now);
            if (e == STOCK_LOG_APP_HIDDEN) focus.onOurAppHidden(now);
            if (e == STOCK_LOG_VOLUME) focus.onVolumeLogged();
        }
        keys.update();
        PressKind knob = knobPress.update(keys.isPressed(TC002_KEY_KNOB), now);
        // inside our app a short knob press switches the mode; outside it moves in the stock UI
        bool switchMode = knob == PRESS_SHORT && focus.isEntered();
        if (knob == PRESS_SHORT && !focus.isEntered()) focus.onKnobShortPress();
        if (knob == PRESS_LONG) focus.onKnobLongPress(now);
        if (focus.isShown() != wasShown) logLine("our app %s", focus.isShown() ? "shown" : "hidden");
        if (focus.isEntered() != wasEntered) logLine("%s our app", focus.isEntered() ? "entered" : "left");
        ButtonEvent button = BUTTON_NONE;
        if (minusPress.update(keys.isPressed(TC002_KEY_MINUS), now) == PRESS_DOWN) button = BUTTON_LEFT;
        if (plusPress.update(keys.isPressed(TC002_KEY_PLUS), now) == PRESS_DOWN) button = BUTTON_RIGHT;
        PressKind middle = middlePress.update(keys.isPressed(TC002_KEY_MIDDLE), now);
        if (middle == PRESS_SHORT) button = BUTTON_MID_SHORT;
        if (middle == PRESS_LONG) button = BUTTON_MID_LONG;
        // ---- Display ----
        bool changed;
        BeepSignal beep;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (switchMode) buttons_.push_back(BUTTON_MODE);
            if (button != BUTTON_NONE && focus.isEntered()) buttons_.push_back(button);
            changed = screen_.tick(millis(), time(nullptr));
            syncState();
            overlayInput_.entered = focus.isEntered();
            overlayInput_.indicatorActive[TC002_INDICATOR_LOW_BATTERY] =
                battery == TC002_BATTERY_LOW || battery == TC002_BATTERY_CRITICAL;
            overlayInput_.iconActive[TC002_ICON_BATTERY] = battery == TC002_BATTERY_CRITICAL;
            OverlayState overlay = overlayState(overlayInput_, millis(), screen_.state());
            if (overlay != shownOverlay) {
                shownOverlay = overlay;
                changed = true;
            }
            if (changed) {
                memcpy(frame, screen_.frame(), sizeof(frame));
                drawOverlay(frame, overlay);
            }
            beep = screen_.beepRequest;
            screen_.beepRequest = BEEP_NONE;
        }
        if (beep != BEEP_NONE && Config.isAcousticSignalsEnabled()) startBeep(beep, millis());
        stepBeep(millis());
        // ---- Battery ----
        int percent;
        if (ui_.pollBattery(percent)) {
            Tc002BatteryLevel level = nextTc002BatteryLevel(battery, percent);
            if (level != battery || !batteryLogged) logLine("battery %d %%", percent);
            battery = level;
            batteryLogged = true;
        }
        if (batteryReadAt == 0 || millis() - batteryReadAt >= BATTERY_READ_INTERVAL_MS) {
            batteryReadAt = millis();
            ui_.requestBattery();
        }
        if (changed && !output_.show(frame)) logLine("frame refused");
        usleep(TICK_MS * 1000);
    }
    if (beepOn_) ui_.stopAlarm();  // the stock UI would repeat the alarm forever
}

// ---- Threshold signals ----
// Called from the display thread only

void Tc002Hw::startBeep(BeepSignal signal, unsigned long nowMs) {
    logLine("threshold signal: %s", signal == BEEP_RED ? "red" : "yellow");
    if (beepOn_) ui_.stopAlarm();
    beepOn_ = false;
    beepStartMs_ = nowMs;
    beepSignal_ = signal;
}

// The alarm sound on/off by the signal pattern (lib/core/countdown)
void Tc002Hw::stepBeep(unsigned long nowMs) {
    if (beepSignal_ == BEEP_NONE) return;
    unsigned long elapsed = nowMs - beepStartMs_;
    bool on = isBeepOn(beepSignal_, elapsed);
    if (on != beepOn_) {
        if (on) ui_.startAlarm();
        else ui_.stopAlarm();
        beepOn_ = on;
    }
    if (elapsed >= beepPatternLength(beepSignal_)) beepSignal_ = BEEP_NONE;
}

// ---- Hw ----

ButtonEvent Tc002Hw::nextButtonEvent() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (buttons_.empty()) return BUTTON_NONE;
    ButtonEvent event = buttons_.front();
    buttons_.pop_front();
    screen_.finishMessage();  // any button ends the mode name or the config page address
    syncState();
    return event;
}

void Tc002Hw::showSplashScreen(bool) {
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showMessage("BCP Clock", 0xFFFF, DISPLAY_BOOT);
    syncState();
}

void Tc002Hw::displayEventName(const CBCPEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showEventName(event.name());
    syncState();
}

void Tc002Hw::displayEventRound(const CBCPEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showEventRound(event.currentRound());
    syncState();
}

void Tc002Hw::displayCountdown(const CountdownDisplay& countdown) {
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showCountdown(countdown);
    syncState();
}

void Tc002Hw::updateCountdown(const CountdownDisplay& countdown) {
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.updateCountdown(countdown);
    syncState();
}

void Tc002Hw::showModeName(const char *name) {
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showModeName(name, millis());
    syncState();
}

void Tc002Hw::showConfigServerMsg(const char *msg) {
    std::string url = configPageUrl();
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showConfigPage(msg, url);
    syncState();
}

void Tc002Hw::showConfigServerAddress() {
    std::string url = configPageUrl();
    std::lock_guard<std::mutex> lock(mutex_);
    screen_.showConfigPage(nullptr, url);
    syncState();
}

void Tc002Hw::setConnectionAlert(ConnectionProblem problem, bool showIcon) {
    std::lock_guard<std::mutex> lock(mutex_);
    overlayInput_.indicatorActive[TC002_INDICATOR_WIFI] = problem == CONNECTION_WIFI;
    overlayInput_.indicatorActive[TC002_INDICATOR_BCP] = problem == CONNECTION_BCP;
    overlayInput_.iconActive[TC002_ICON_WIFI] = showIcon && problem == CONNECTION_WIFI;
    overlayInput_.iconActive[TC002_ICON_BCP] = showIcon && problem == CONNECTION_BCP;
}

void Tc002Hw::reboot() {
    // The TC001 reboots after repeated connection failures to recover its WiFi; on the TC002 the WiFi belongs to
    // the stock firmware and rebooting the whole clock would disturb its other apps: only the alert stays
    logLine("connection failures: no reboot on the TC002");
}
