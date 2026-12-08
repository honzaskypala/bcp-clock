// Arduino String for the TC002 daemon: the subset used by lib/core and ArduinoJson, backed by std::string
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "WString.h"
#include "Arduino.h"
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>

// Arduino returns a dummy char for an index out of range; writes to it are lost
char& String::operator[](unsigned int index) {
    static char dummy;
    if (index >= s_.length()) {
        dummy = 0;
        return dummy;
    }
    return s_[index];
}

// ---- Comparison ----

bool String::startsWith(const String& prefix) const {
    return s_.compare(0, prefix.s_.length(), prefix.s_) == 0;
}

bool String::endsWith(const String& suffix) const {
    return s_.length() >= suffix.s_.length() &&
           s_.compare(s_.length() - suffix.s_.length(), suffix.s_.length(), suffix.s_) == 0;
}

// ---- Search ----

int String::indexOf(char c, unsigned int from) const {
    if (from >= s_.length()) return -1;
    size_t pos = s_.find(c, from);
    return pos == std::string::npos ? -1 : static_cast<int>(pos);
}

int String::indexOf(const String& s, unsigned int from) const {
    if (from >= s_.length()) return -1;
    size_t pos = s_.find(s.s_, from);
    return pos == std::string::npos ? -1 : static_cast<int>(pos);
}

// ---- Modification ----

// Arduino swaps the bounds when from > to and clamps them to the length
String String::substring(unsigned int from, unsigned int to) const {
    if (from > to) {
        unsigned int tmp = from;
        from = to;
        to = tmp;
    }
    if (from >= s_.length()) return String();
    if (to > s_.length()) to = s_.length();
    return String(s_.substr(from, to - from));
}

void String::remove(unsigned int index) {
    if (index < s_.length()) s_.erase(index);
}

void String::remove(unsigned int index, unsigned int count) {
    if (index < s_.length()) s_.erase(index, count);
}

void String::replace(char find, char replacement) {
    for (char& c : s_) {
        if (c == find) c = replacement;
    }
}

void String::replace(const String& find, const String& replacement) {
    if (find.s_.empty()) return;
    size_t pos = 0;
    while ((pos = s_.find(find.s_, pos)) != std::string::npos) {
        s_.replace(pos, find.s_.length(), replacement.s_);
        pos += replacement.s_.length();
    }
}

void String::trim() {
    size_t begin = 0;
    while (begin < s_.length() && isspace(static_cast<unsigned char>(s_[begin]))) begin++;
    size_t end = s_.length();
    while (end > begin && isspace(static_cast<unsigned char>(s_[end - 1]))) end--;
    s_ = s_.substr(begin, end - begin);
}

void String::toLowerCase() {
    for (char& c : s_) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
}

void String::toUpperCase() {
    for (char& c : s_) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
}

// ---- Conversion ----

long String::toInt() const {
    return atol(s_.c_str());
}

// ---- Concatenation ----

String operator+(const String& a, const String& b) {
    String r(a);
    r += b;
    return r;
}

String operator+(const String& a, const char* b) {
    String r(a);
    r += b;
    return r;
}

String operator+(const char* a, const String& b) {
    String r(a);
    r += b;
    return r;
}

String operator+(const String& a, char b) {
    String r(a);
    r += b;
    return r;
}

// ---- Serial console ----

HardwareSerial Serial;

size_t HardwareSerial::write(uint8_t c) {
    return fputc(c, stdout) == EOF ? 0 : 1;
}

size_t HardwareSerial::write(const uint8_t* buffer, size_t size) {
    return fwrite(buffer, 1, size, stdout);
}
