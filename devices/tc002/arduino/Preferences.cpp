// ESP32 Preferences (NVS) for the TC002 daemon: namespaces kept in one JSON file, $BCP_DATA_DIR/settings.json
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "Preferences.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>


struct Preferences::Store {
    JsonDocument doc;   // the whole file
    std::string name;   // namespace
    bool readOnly = false;
    bool dirty = false;

    JsonObject ns() { return doc[name.c_str()].as<JsonObject>(); }
    JsonVariant value(const char* key) { return ns()[key]; }  // reading only: null for a missing key
    // writing: creates the key
    template <typename T> void set(const char* key, T v) { ns()[key] = v; dirty = true; }
    bool canWrite() const { return !readOnly; }
};

// Read on first use: lib/config loads its settings during static initialisation
const std::string& Preferences::storageDir() {
    static const std::string dir = getenv("BCP_DATA_DIR") ? getenv("BCP_DATA_DIR") : "/data/bcp";
    return dir;
}

static std::string settingsPath() {
    return Preferences::storageDir() + "/settings.json";
}

Preferences::Preferences() {}

Preferences::~Preferences() {
    end();
}

// ---- Namespace ----

bool Preferences::begin(const char* name, bool readOnly, const char*) {
    end();
    Store* s = new Store();
    s->name = name;
    s->readOnly = readOnly;

    std::string text;
    FILE* f = fopen(settingsPath().c_str(), "r");
    if (f) {
        char buffer[1024];
        size_t n;
        while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0) text.append(buffer, n);
        fclose(f);
    }
    if (text.empty() || deserializeJson(s->doc, text.c_str()) || !s->doc.is<JsonObject>()) {
        s->doc.to<JsonObject>();  // missing or broken file: empty storage
    }
    if (!s->doc[name].is<JsonObject>()) {
        if (readOnly) {
            delete s;
            return false;
        }
        s->doc[name].to<JsonObject>();
        s->dirty = true;
    }
    store_ = s;
    return true;
}

void Preferences::end() {
    if (!store_) return;
    if (store_->dirty && store_->canWrite()) {
        String text;
        serializeJsonPretty(store_->doc, text);
        mkdir(storageDir().c_str(), 0755);  // first write; fails harmlessly when it exists
        std::string tmp = settingsPath() + ".tmp";
        FILE* f = fopen(tmp.c_str(), "w");
        if (f) {
            bool ok = fwrite(text.c_str(), 1, text.length(), f) == text.length();
            ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
            fclose(f);
            if (ok) rename(tmp.c_str(), settingsPath().c_str());
        }
    }
    delete store_;
    store_ = nullptr;
}

bool Preferences::clear() {
    if (!store_ || !store_->canWrite()) return false;
    store_->doc[store_->name.c_str()].to<JsonObject>();
    store_->dirty = true;
    return true;
}

bool Preferences::remove(const char* key) {
    if (!store_ || !store_->canWrite()) return false;
    store_->ns().remove(key);
    store_->dirty = true;
    return true;
}

// ---- Writing ----

size_t Preferences::putBool(const char* key, bool value) {
    if (!store_ || !store_->canWrite()) return 0;
    store_->set(key, value);
    return 1;
}

size_t Preferences::putUChar(const char* key, uint8_t value) {
    if (!store_ || !store_->canWrite()) return 0;
    store_->set(key, value);
    return 1;
}

size_t Preferences::putLong(const char* key, int32_t value) {
    if (!store_ || !store_->canWrite()) return 0;
    store_->set(key, value);
    return 4;
}

size_t Preferences::putString(const char* key, const char* value) {
    if (!store_ || !store_->canWrite() || !value) return 0;
    store_->set(key, value);
    return strlen(value);
}

size_t Preferences::putBytes(const char* key, const void* value, size_t length) {
    if (!store_ || !store_->canWrite() || !value) return 0;
    static const char* digits = "0123456789abcdef";
    std::string hex;
    const uint8_t* bytes = static_cast<const uint8_t*>(value);
    for (size_t i = 0; i < length; i++) {
        hex += digits[bytes[i] >> 4];
        hex += digits[bytes[i] & 0x0F];
    }
    JsonObject o = store_->ns()[key].to<JsonObject>();
    o["hex"] = hex.c_str();
    store_->dirty = true;
    return length;
}

// ---- Reading: another type than stored gives the default ----

PreferenceType Preferences::getType(const char* key) {
    if (!store_) return PT_INVALID;
    JsonVariant v = store_->value(key);
    if (v.is<const char*>()) return PT_STR;
    return v.is<int32_t>() ? PT_I32 : PT_INVALID;
}

bool Preferences::getBool(const char* key, bool defaultValue) {
    if (!store_) return defaultValue;
    JsonVariant v = store_->value(key);
    return v.is<bool>() ? v.as<bool>() : defaultValue;
}

uint8_t Preferences::getUChar(const char* key, uint8_t defaultValue) {
    if (!store_) return defaultValue;
    JsonVariant v = store_->value(key);
    return v.is<uint8_t>() ? v.as<uint8_t>() : defaultValue;
}

int32_t Preferences::getLong(const char* key, int32_t defaultValue) {
    if (!store_) return defaultValue;
    JsonVariant v = store_->value(key);
    return v.is<int32_t>() ? v.as<int32_t>() : defaultValue;
}

String Preferences::getString(const char* key, const String& defaultValue) {
    if (!store_) return defaultValue;
    JsonVariant v = store_->value(key);
    return v.is<const char*>() ? String(v.as<const char*>()) : defaultValue;
}

static bool decodeHex(const char* hex, std::string& out) {
    out.clear();
    size_t n = strlen(hex);
    if (n % 2) return false;
    for (size_t i = 0; i < n; i += 2) {
        char pair[3] = {hex[i], hex[i + 1], 0};
        char* end;
        long b = strtol(pair, &end, 16);
        if (*end) return false;
        out += static_cast<char>(b);
    }
    return true;
}

size_t Preferences::getBytesLength(const char* key) {
    if (!store_) return 0;
    JsonVariant hex = store_->value(key)["hex"];
    std::string bytes;
    return hex.is<const char*>() && decodeHex(hex.as<const char*>(), bytes) ? bytes.size() : 0;
}

size_t Preferences::getBytes(const char* key, void* buffer, size_t maxLength) {
    if (!store_) return 0;
    JsonVariant hex = store_->value(key)["hex"];
    std::string bytes;
    if (!hex.is<const char*>() || !decodeHex(hex.as<const char*>(), bytes) || bytes.size() > maxLength) return 0;
    memcpy(buffer, bytes.data(), bytes.size());
    return bytes.size();
}
