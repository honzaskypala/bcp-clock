// Stand-in for lib/wifimgr in the TC002 daemon: the display firmware manages WiFi, no networks are stored here.
// Lets lib/config build with BCP_FEATURE_WIFIMGR=1, which the BCP mode requires (lib/features).
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include "WString.h"

class CWifiMgr {
public:
    static constexpr bool HAS_OPEN_NETWORK_OPTION = false;
    bool eraseStoredNetworks() { return false; }
    bool removeStoredNetwork(const char*) { return false; }
    String buildStoredWifisHtml() { return String(); }  // no stored networks section on the config page
};

static CWifiMgr WifiMgr;
