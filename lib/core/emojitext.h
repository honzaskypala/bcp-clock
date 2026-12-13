// Emoji sequences of a text replaced by one private use code point each, so that fonts and canvases handle
// an emoji as a single character
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <Arduino.h>

struct EmojiKey {
    uint32_t first;    // first code point of the sequence
    uint32_t second;   // the other one of a flag or a joined (ZWJ) sequence; 0 = a single code point
};

const uint32_t EMOJI_FIRST_CODE = 0xE000;   // code point of keys[0], keys[i] gets EMOJI_FIRST_CODE + i

// keys are sorted by (first, second). Sequences not in keys stay as they are; variation selectors and skin
// tones after a replaced emoji are dropped.
String replaceEmoji(const char* text, const EmojiKey* keys, uint16_t count);
