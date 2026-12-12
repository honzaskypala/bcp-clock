// ESP32 Preferences (NVS) for the TC002 daemon: namespaces kept in one JSON file, $BCP_DATA_DIR/settings.json
// (default /data/bcp; an environment variable, as lib/config reads its settings before main())
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include "WString.h"

// As NVS: a value read with another type than it was stored with gives the default; a read-only begin()
// fails while the namespace does not exist. Bytes are stored as {"hex": "..."}. Changes are written to the
// file (atomically: temporary file + rename) by end().
// Value types of the ESP32 core; the shim only knows strings and integers (reported as PT_I32)
typedef enum {
    PT_I8, PT_U8, PT_I16, PT_U16, PT_I32, PT_U32, PT_I64, PT_U64, PT_STR, PT_BLOB, PT_INVALID
} PreferenceType;

class Preferences {
public:
    Preferences();
    ~Preferences();
    Preferences(const Preferences&) = delete;
    Preferences& operator=(const Preferences&) = delete;

    static const std::string& storageDir();  // shim only, not in the ESP32 API

    bool begin(const char* name, bool readOnly = false, const char* partitionLabel = nullptr);
    void end();
    bool clear();
    bool remove(const char* key);

    size_t putBool(const char* key, bool value);
    size_t putUChar(const char* key, uint8_t value);
    size_t putLong(const char* key, int32_t value);
    size_t putString(const char* key, const char* value);
    size_t putString(const char* key, const String& value) { return putString(key, value.c_str()); }
    size_t putBytes(const char* key, const void* value, size_t length);

    PreferenceType getType(const char* key);
    bool getBool(const char* key, bool defaultValue = false);
    uint8_t getUChar(const char* key, uint8_t defaultValue = 0);
    int32_t getLong(const char* key, int32_t defaultValue = 0);
    String getString(const char* key, const String& defaultValue = String());
    size_t getBytesLength(const char* key);
    size_t getBytes(const char* key, void* buffer, size_t maxLength);

private:
    struct Store;
    Store* store_ = nullptr;
};
