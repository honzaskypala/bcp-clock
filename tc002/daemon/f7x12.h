// Countdown font 7x12 pixels, fixed width digits with 2 px strokes, for the TC002 display (52x16)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <Arduino.h>

// '-' to ':' like F4x6. F7x12: 2 px around the colon (mm:ss 36 px); F7x12_NarrowColon: 1 px (h:mm:ss 45 px)
const uint8_t F7x12Bitmaps[] PROGMEM = {
    0xFF, 0xC0, 0xC7, 0x8D, 0xB3, 0x63, 0x87, 0x0E,
    0x1C, 0x6C, 0xDB, 0x1E, 0x30, 0x7D, 0xFF, 0x1E,
    0x3C, 0x78, 0xF1, 0xE3, 0xC7, 0x8F, 0xFB, 0xE0,
    0x18, 0x71, 0xE0, 0xC1, 0x83, 0x06, 0x0C, 0x18,
    0x31, 0xFB, 0xF0, 0x7D, 0xFF, 0x18, 0x30, 0x61,
    0xCF, 0x38, 0xE1, 0x83, 0xFF, 0xF0, 0x7D, 0xFF,
    0x18, 0x30, 0x67, 0x8F, 0x03, 0x07, 0x8F, 0xFB,
    0xE0, 0xC7, 0x8F, 0x1E, 0x3C, 0x7F, 0xFF, 0x83,
    0x06, 0x0C, 0x18, 0x30, 0xFF, 0xFF, 0x06, 0x0F,
    0xDF, 0xC1, 0x83, 0x07, 0x8F, 0xFB, 0xE0, 0x7D,
    0xFF, 0x1E, 0x0C, 0x1F, 0xBF, 0xE3, 0xC7, 0x8F,
    0xFB, 0xE0, 0xFF, 0xFC, 0x18, 0x30, 0xC3, 0x0C,
    0x18, 0x30, 0x60, 0xC1, 0x80, 0x7D, 0xFF, 0x1E,
    0x3C, 0x6F, 0x9F, 0x63, 0xC7, 0x8F, 0xFB, 0xE0,
    0x7D, 0xFF, 0x1E, 0x3C, 0x7F, 0xDF, 0x83, 0x07,
    0x8F, 0xFB, 0xE0, 0xF0, 0xF0,
};

const GFXglyph F7x12Glyphs[] PROGMEM = {
    {    0, 5,  2, 6, 0,  -7 },   // '-'
    {    0, 0,  0, 0, 0,   0 },   // '.'
    {    2, 7, 12, 8, 0, -12 },   // 'X' bitmap mapped to '/'
    {   13, 7, 12, 8, 0, -12 },   // '0'
    {   24, 7, 12, 8, 0, -12 },   // '1'
    {   35, 7, 12, 8, 0, -12 },   // '2'
    {   46, 7, 12, 8, 0, -12 },   // '3'
    {   57, 7, 12, 8, 0, -12 },   // '4'
    {   68, 7, 12, 8, 0, -12 },   // '5'
    {   79, 7, 12, 8, 0, -12 },   // '6'
    {   90, 7, 12, 8, 0, -12 },   // '7'
    {  101, 7, 12, 8, 0, -12 },   // '8'
    {  112, 7, 12, 8, 0, -12 },   // '9'
    {  123, 2,  6, 5, 1,  -9 },   // ':'
};

const GFXfont F7x12 PROGMEM = {
    (uint8_t*)  F7x12Bitmaps,
    (GFXglyph*) F7x12Glyphs,
    45, 58, 13
};

const GFXglyph F7x12Glyphs_NarrowColon[] PROGMEM = {
    {    0, 5,  2, 6, 0,  -7 },   // '-'
    {    0, 0,  0, 0, 0,   0 },   // '.'
    {    2, 7, 12, 8, 0, -12 },   // 'X' bitmap mapped to '/'
    {   13, 7, 12, 8, 0, -12 },   // '0'
    {   24, 7, 12, 8, 0, -12 },   // '1'
    {   35, 7, 12, 8, 0, -12 },   // '2'
    {   46, 7, 12, 8, 0, -12 },   // '3'
    {   57, 7, 12, 8, 0, -12 },   // '4'
    {   68, 7, 12, 8, 0, -12 },   // '5'
    {   79, 7, 12, 8, 0, -12 },   // '6'
    {   90, 7, 12, 8, 0, -12 },   // '7'
    {  101, 7, 12, 8, 0, -12 },   // '8'
    {  112, 7, 12, 8, 0, -12 },   // '9'
    {  123, 2,  6, 3, 0,  -9 },   // ':' 1 px around
};

const GFXfont F7x12_NarrowColon PROGMEM = {
    (uint8_t*)  F7x12Bitmaps,
    (GFXglyph*) F7x12Glyphs_NarrowColon,
    45, 58, 13
};
