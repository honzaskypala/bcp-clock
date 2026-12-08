// Countdown fonts of the TC002 derived from the TC001 fonts
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <f3x5.h>

// F3x5_Fixed with a narrow colon (one column gap on both sides): h:mm:ss at 2x is 46 px instead of 54 px,
// so it fits the 52 px width. Shares the bitmaps of F3x5.
const GFXglyph F3x5Glyphs_NarrowColon[] PROGMEM = {
    { 198, 2, 1, 4, 1, -3 },   // '-'
    {   0, 0, 0, 0, 0,  0 },   // '.'
    { 505, 3, 5, 4, 0, -5 },   // 'X' bitmap mapped to '/'
    { 483, 3, 5, 4, 0, -5 },   // '0'
    { 127, 3, 5, 4, 0, -5 },   // '1'
    {  68, 3, 5, 4, 0, -5 },   // '2'
    { 485, 3, 5, 4, 0, -5 },   // '3'
    { 128, 3, 5, 4, 0, -5 },   // '4'
    { 487, 3, 5, 4, 0, -5 },   // '5'
    { 489, 3, 5, 4, 0, -5 },   // '6'
    { 153, 3, 5, 4, 0, -5 },   // '7'
    { 102, 3, 5, 4, 0, -5 },   // '8'
    { 173, 3, 5, 4, 0, -5 },   // '9'
    { 197, 1, 3, 2, 0, -4 },   // ':' advance 2 instead of 4
};

const GFXfont F3x5_NarrowColon PROGMEM = {
    (uint8_t  *) F3x5Bitmaps,
    (GFXglyph *) F3x5Glyphs_NarrowColon,
    45, 58, 6
};
