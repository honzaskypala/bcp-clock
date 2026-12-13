// Structure of a colour emoji font: 4 bits per pixel, indices into a palette
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <Arduino.h>
#include <emojitext.h>

const uint8_t EMOJI_TRANSPARENT = 0;    // palette indices with a special meaning
const uint8_t EMOJI_TEXT_COLOR = 15;    // the current text colour, for monochrome symbols

struct EmojiGlyph {
    uint16_t offset;       // first byte in the bitmaps; rows are not padded, high nibble first
    uint8_t width, height;
    int8_t yOffset;        // top row relative to the baseline
};

struct EmojiFont {
    const EmojiKey *keys;      // glyphs[i] draws the emoji of keys[i], code point EMOJI_FIRST_CODE + i
    const EmojiGlyph *glyphs;
    const uint8_t *bitmaps;
    const uint16_t *palette;   // RGB565, 15 entries (index 0 unused)
    uint16_t count;
};

// Glyph of a code point, nullptr if it is no emoji of the font
inline const EmojiGlyph *findEmojiGlyph(const EmojiFont *font, uint32_t cp) {
    if (font == nullptr || cp < EMOJI_FIRST_CODE || cp >= EMOJI_FIRST_CODE + font->count) return nullptr;
    return &font->glyphs[cp - EMOJI_FIRST_CODE];
}
