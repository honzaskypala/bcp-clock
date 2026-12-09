// Arduino String for the TC002 daemon: the subset used by lib/core and ArduinoJson, backed by std::string
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stddef.h>
#include <string>

class String {
public:
    String() = default;
    String(const char* s) : s_(s ? s : "") {}  // nullptr = empty, as in Arduino
    String(const std::string& s) : s_(s) {}
    explicit String(char c) : s_(1, c) {}
    explicit String(int value) : s_(std::to_string(value)) {}
    explicit String(unsigned int value) : s_(std::to_string(value)) {}
    explicit String(long value) : s_(std::to_string(value)) {}
    explicit String(unsigned long value) : s_(std::to_string(value)) {}

    String& operator=(const char* s) { s_ = s ? s : ""; return *this; }

    // ---- Access ----
    const char* c_str() const { return s_.c_str(); }
    unsigned int length() const { return static_cast<unsigned int>(s_.length()); }
    bool isEmpty() const { return s_.empty(); }
    char charAt(unsigned int index) const { return index < s_.length() ? s_[index] : 0; }
    char operator[](unsigned int index) const { return charAt(index); }
    char& operator[](unsigned int index);
    const std::string& str() const { return s_; }
    bool reserve(unsigned int size) { s_.reserve(size); return true; }

    // ---- Appending ----
    bool concat(const String& s) { s_ += s.s_; return true; }
    bool concat(const char* s) { if (!s) return false; s_ += s; return true; }
    bool concat(char c) { s_ += c; return true; }
    String& operator+=(const String& s) { concat(s); return *this; }
    String& operator+=(const char* s) { concat(s); return *this; }
    String& operator+=(char c) { concat(c); return *this; }

    // ---- Comparison ----
    bool equals(const String& s) const { return s_ == s.s_; }
    bool equals(const char* s) const { return s_ == (s ? s : ""); }
    bool operator==(const String& s) const { return equals(s); }
    bool operator==(const char* s) const { return equals(s); }
    bool operator!=(const String& s) const { return !equals(s); }
    bool operator!=(const char* s) const { return !equals(s); }
    bool operator<(const String& s) const { return s_ < s.s_; }
    bool startsWith(const String& prefix) const;
    bool endsWith(const String& suffix) const;

    // ---- Search ----
    int indexOf(char c, unsigned int from = 0) const;
    int indexOf(const String& s, unsigned int from = 0) const;

    // ---- Modification ----
    String substring(unsigned int from) const { return substring(from, length()); }
    String substring(unsigned int from, unsigned int to) const;
    void remove(unsigned int index);
    void remove(unsigned int index, unsigned int count);
    void replace(char find, char replacement);
    void replace(const String& find, const String& replacement);
    void trim();
    void toLowerCase();
    void toUpperCase();

    // ---- Conversion ----
    long toInt() const;

private:
    std::string s_;
};

String operator+(const String& a, const String& b);
String operator+(const String& a, const char* b);
String operator+(const char* a, const String& b);
String operator+(const String& a, char b);
