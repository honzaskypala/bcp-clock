// ESP32 WiFi Manager with captive portal for BCP clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <vector>

class CWifiMgr {
public:
    // ---- Public API ----
    static constexpr bool HAS_OPEN_NETWORK_OPTION = true;  // shown on the config page
    void setOpenNetworksEnabled(bool enabled) { openNetworksEnabled_ = enabled; }  // unknown ones, before connect()
    // allowPortal = false: only known (and, if enabled, open) networks, no captive portal when they fail (unless
    // enforcePortal)
    bool connect(bool enforcePortal = false, uint32_t portalTimeoutMs = 0, Print *usrMsg = &Serial,
                 bool allowPortal = true);
    void abortPortal() { abortPortal_ = true; }  // from another task: leave the portal without a connection
    bool isConnected() const { return connected_; }
    bool eraseStoredNetworks();
    bool listStoredNetworks(std::vector<String>& out);
    bool removeStoredNetwork(const char* ssid);
    inline bool hasTimeSyncFailed() const { return timeSyncFailed_; }

    String buildStoredWifisHtml();

private:
    Print *usrMsg_   = &Serial;  // Optional user messages output

    // ---- Core state ----
    volatile bool connected_ = false;
    volatile bool abortPortal_ = false;
    bool openNetworksEnabled_ = false;

    // ---- Core steps ----
    bool scanAndSort();
    void allocScanArrays(int count);
    bool loadDriverScanResults(int n);
    void loadFallbackScanResults(int n);
    void sortScanByRssi();
    void freeScanData();
    bool tryKnownNetworks();
    bool tryOpenNetworks();
    bool attemptConnect(const char* ssid, const char* pass, uint32_t timeoutMs);

    // ---- Credentials storage ----
    bool saveCredential(const char* ssid, const char* pass);
    bool getCredential(const char* ssid, String& outPass);
    bool beginPrefs(bool readOnly);
    String readStoredList();

    void ensureStaModeForScan();

    // ---- Portal ----
    void startConfigPortal();
    void startAccessPoint();
    void registerPortalRoutes();
    void runPortal(uint32_t timeoutMs);
    void stopPortal();

    // ---- HTTP Handlers ----
    void handleRoot();
    void appendScannedNetworksHtml(String& html);
    void handleRescan();
    void handleConnect();
    void handleDelete();
    void handleCaptive();
    void handleNotFound();
    void handleDeleteAll();

    // ---- Time sync ----
    bool syncTime(uint32_t timeoutMs = 10000);  // CHANGED: now returns success/failure
    void printLocalTime();
    bool timeSyncFailed_ = false;

    // ---- Helpers ----
    static inline bool isOpenEncryption(int enc) { return enc == WIFI_AUTH_OPEN; }
    static const char* wifiAuthModeToString(uint8_t m);

    // ---- Preferences storage ----
    Preferences prefs_;

    // ---- DNS and HTTP servers for captive portal ----
    DNSServer dnsServer_;
    WebServer server_{80};
    bool portalActive_ = false;
    uint32_t lastPortalActivityMs_ = 0;  // millis() of portal start or last page load, for the portal timeout

    // ---- Wi-Fi scan results ----
    int*     scanIdx_   = nullptr;
    int*     scanRssi_  = nullptr;
    String*  scanSsid_  = nullptr;
    uint8_t* scanEnc_   = nullptr;
    int*     scanChan_  = nullptr;
    int      scanCount_ = 0;
};

// ---- Singleton instance ----
extern CWifiMgr WifiMgr;