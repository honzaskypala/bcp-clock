// Arduino WiFi for the TC002 daemon: the display firmware manages WiFi, only the types lib/config names
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include "WString.h"

class IPAddress {
public:
    String toString() const { return "0.0.0.0"; }  // only in dev log texts of lib/config
};

class WiFiClass {
public:
    IPAddress localIP() const { return IPAddress(); }
};

static WiFiClass WiFi;
