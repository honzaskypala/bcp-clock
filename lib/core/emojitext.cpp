// Emoji sequences of a text replaced by one private use code point each
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "emojitext.h"

static const uint32_t ZERO_WIDTH_JOINER = 0x200D;

static bool isRegionalIndicator(uint32_t cp) { return cp >= 0x1F1E6 && cp <= 0x1F1FF; }
static bool isModifier(uint32_t cp) { return cp == 0xFE0F || cp == 0xFE0E || (cp >= 0x1F3FB && cp <= 0x1F3FF); }

// Next code point of a UTF-8 text and the position behind it; an invalid byte is returned alone
static uint32_t readCodePoint(const char*& p) {
    uint8_t c = *p;
    if (c == 0) return 0;
    p++;
    if (c < 0xC0 || c >= 0xF8) return c;
    int rest = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
    uint32_t cp = c & (0x3F >> rest);
    for (int i = 0; i < rest; i++) {
        if ((p[i] & 0xC0) != 0x80) return c;
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    p += rest;
    return cp;
}

static uint32_t peekCodePoint(const char* p) { return readCodePoint(p); }

static int findKey(const EmojiKey* keys, uint16_t count, uint32_t first, uint32_t second) {
    int low = 0, high = (int)count - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        const EmojiKey& key = keys[mid];
        if (key.first == first && key.second == second) return mid;
        if (key.first < first || (key.first == first && key.second < second)) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

// Sequence of two or more code points starting with first; p is advanced only when it is one of keys
static int findSequence(const EmojiKey* keys, uint16_t count, uint32_t first, const char*& p) {
    const char* q = p;
    int index = -1;
    if (isRegionalIndicator(first)) {
        uint32_t second = readCodePoint(q);
        if (isRegionalIndicator(second)) index = findKey(keys, count, first, second);
    } else {
        while (isModifier(peekCodePoint(q))) readCodePoint(q);
        if (readCodePoint(q) == ZERO_WIDTH_JOINER) index = findKey(keys, count, first, readCodePoint(q));
    }
    if (index >= 0) p = q;
    return index;
}

static void appendUtf8(String& out, uint32_t cp) {   // code points of the private use area: 3 bytes
    out += (char)(0xE0 | (cp >> 12));
    out += (char)(0x80 | ((cp >> 6) & 0x3F));
    out += (char)(0x80 | (cp & 0x3F));
}

String replaceEmoji(const char* text, const EmojiKey* keys, uint16_t count) {
    String result;
    result.reserve(strlen(text));
    const char* p = text;
    while (*p) {
        const char* start = p;
        uint32_t cp = readCodePoint(p);
        if (cp >= EMOJI_FIRST_CODE && cp < EMOJI_FIRST_CODE + count) continue;  // would show as an emoji
        int index = findSequence(keys, count, cp, p);
        if (index < 0) index = findKey(keys, count, cp, 0);
        if (index < 0) {
            // a flag without a drawing stays whole, so that its second letter does not pair with the next one
            if (isRegionalIndicator(cp) && isRegionalIndicator(peekCodePoint(p))) readCodePoint(p);
            while (start < p) result += *start++;
            continue;
        }
        while (isModifier(peekCodePoint(p))) readCodePoint(p);
        appendUtf8(result, EMOJI_FIRST_CODE + index);
    }
    return result;
}
