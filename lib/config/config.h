// Configuration management for BCP-clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

#ifndef CONFIG_H
#define CONFIG_H

#include <buildfeatures.h>
#include <Arduino.h>
#include <WebServer.h>
#include <Preferences.h>

struct ConfigValues {
    String event;
    long yellow, red;   // seconds
    bool beep;          // acoustic signals at thresholds
    String hostname;
    bool openNetworks;  // connect to unknown open WiFi networks
    uint8_t mode;       // ModeId of the last mode
#if BCP_MODE_OFFLINE
    long offline;       // seconds, length of the offline countdown
#endif
#if BCP_MODE_CHESS
    long chess;         // seconds, chess clock round (both players)
#endif
#if BCP_FEATURE_BRIGHTNESS
    uint8_t brightness; // percent, 10..100 step 10
#endif
};

// Reads the configuration from an opened Preferences namespace, defaults for missing keys
ConfigValues readConfig(Preferences& prefs);

class CConfig {
public:
    // ---- Configuration parameter getters ----
    const String& eventId() const { return event_; }
    long yellowThreshold() const { return yellow_; }
    long redThreshold() const { return red_; }
    bool isAcousticSignalsEnabled() const { return beep_; }
    const String& hostname() const { return hostname_; }
    bool isOpenNetworksEnabled() const { return openNetworks_; }
    uint8_t mode() const { return mode_; }  // ModeId of the last mode, also when not in the build
#if BCP_MODE_OFFLINE
    long offlineLength() const { return offline_; }
#endif
#if BCP_MODE_CHESS
    long chessLength() const { return chess_; }  // whole round, each player has half
#endif
#if BCP_FEATURE_BRIGHTNESS
    uint8_t brightness() const { return brightness_; }  // display brightness in percent
#endif

    // ---- State saved outside the config page ----
    void setMode(uint8_t mode);             // saved right away
    // State of a mode (plain data) in NVS namespace "state"; load fails if missing or of another size
    bool loadState(const char *key, void *data, size_t size);
    void saveState(const char *key, const void *data, size_t size);

    // ---- Erase configuration from persistent storage ----
    void erase();
    
    // ---- Configuration HTTP server ----
    void startConfigServer(unsigned long timeoutMs = 5UL * 60UL * 1000UL); // default 5 minutes; 0 = no timeout
    void stopConfigServer();
    void handleClient(); // pump HTTP requests
    bool isConfigServerRunning() const { return configServer != nullptr; }
    // Called by the main loop: takes over a configuration saved on the config page, false if there is none.
    // The page handler runs in another task and never writes the values read by the main loop (see below).
    bool applyConfigUpdate();

private:
    // ---- Singleton related ----
    CConfig();
    CConfig(const CConfig&) = delete;
    CConfig& operator=(const CConfig&) = delete;
    friend CConfig& getConfigInstance();

    // ---- Configuration parameters ----
    String event_;
    long yellow_, red_;
    bool beep_;
    String hostname_;
    bool openNetworks_;
    uint8_t mode_;
#if BCP_MODE_OFFLINE
    long offline_;
#endif
#if BCP_MODE_CHESS
    long chess_;
#endif
#if BCP_FEATURE_BRIGHTNESS
    uint8_t brightness_;
#endif
    ConfigValues currentValues() const;   // of the members
    void savePreferences(const ConfigValues& v);
    
    // ---- Configuration HTTP server ----
    WebServer* configServer = nullptr;
    void handleConfigRoot();
    String statusMessage();
    String buildLoginPage();
    void handleLogin();
    void appendConfigFormHtml(String& html, const ConfigValues& v);
    ConfigValues formValues();   // pending values if there are any, else the current ones
    void handleConfigPost();
#if BCP_FEATURE_WIFIMGR
    void handleWifiDelete();
    void handleWifiDeleteAll();
#endif
#if BCP_FEATURE_MDNS
    void startMdns(const String& hostname);
#endif

    // ---- Config page password ----
    // Stored as "salt$hex(SHA-256(salt + password))", empty = the page is open. A browser that logged in holds
    // the session token in a cookie; the token is kept in RAM only. Used by the config server task.
    String passwordHash_;
    String sessionToken_;
    bool isAuthorized();               // no password, or the request carries the session cookie
    void startSession();               // sends the session cookie with the current response
    void setPassword(const String& password);  // empty removes it; logs out all browsers

    // ---- HTTP server timeout tracking ----
    unsigned long _serverStartMs;   // millis() when server started/reset
    unsigned long _serverTimeoutMs; // 0 = no timeout

    // Start/stop run in loop(), handleClient() in the Tc001 event task (same core, they preempt each other)
    SemaphoreHandle_t serverMutex_;

    // The config page handler (event task on the TC001) never writes the members above: a saved form goes to
    // pending_ (and NVS), applyConfigUpdate() copies it to the members in the main loop. The members are written
    // only by the main loop; the handler reads them, and applyConfigUpdate() writes them, under valuesMutex_.
    // Lock order: serverMutex_, then valuesMutex_.
    SemaphoreHandle_t valuesMutex_;
    ConfigValues pending_;
    volatile bool updatePending_ = false;

    // ---- Helpers ----
    bool ensureNvsReady();
};

extern CConfig& Config;

#endif