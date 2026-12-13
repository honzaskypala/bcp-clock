# Emoji

Tournament names on BCP contain emoji. With `BCP_FEATURE_EMOJI` (on in the TC001 release and on the TC002) the
name is scrolled with its emoji drawn in colour; an emoji without a drawing is left out. Without the feature,
and in other texts, no emoji is drawn.

## What is drawn

- Every emoji found in the names of the BCP tournaments of the ten most played Warhammer games (96 772 events,
  checked 2026-12-13: 188 names with emoji, 66 different ones).
- A basic set of faces and symbols.
- The flags of the sovereign states: UN members, Vatican City, Palestine, Taiwan and Kosovo. No flags of
  dependent territories or of England, Scotland and Wales.

A skin tone and a variation selector are ignored. A joined (ZWJ) sequence without a drawing shows its known
parts; a pair of regional indicators without a flag shows its two letters.

## How it works

1. `replaceEmoji()` (`lib/core/emojitext`) replaces each known sequence of the name by one code point of the
   private use area: `U+E000` + the index in `EmojiKeys`.
2. `ScrollingText` does that when it gets an `EmojiFont`, and `UTF8canvas16` draws those code points from it.
3. An `EmojiFont` (`lib/gfx/emojifont.h`) has 4 bits per pixel: transparent, 14 colours, the text colour.

| | TC001 (with F3x5) | TC002 (with F4x6Text) | AWTRIX NG (with `large`) |
|---|---|---|---|
| Emoji height | 7 rows | 9 rows | 9 rows |
| Flags | 9x6 | 12x8 | 12x8 |
| Bitmaps | `lib/gfx/f3x5-emoji.h` | `devices/tc002/daemon/f4x6text-emoji.h` | in `bcp.ax` |

The fonts of AWTRIX NG show an emoji as `?`, so there the app draws a name with an emoji itself: the text with
`text()`, the emoji with `rect_fill()`, scrolled by the app (`split_name()`, `draw_name()`). A name without an
emoji of the app is left to `scroll_text()`. Typographic apostrophes, quotes and
the ellipsis are shown as `'`, `"` and `...`; other characters the fonts of AWTRIX NG cannot draw (they would show
as `?`) are left out of the name (`TEXT_RANGES` in `bcp.ax`).

## Drawings

| File | Content |
|---|---|
| `lib/gfx/fonts/f3x5-emoji.txt` | emoji for the TC001 |
| `devices/tc002/fonts/f4x6text-emoji.txt` | emoji for the TC002 and AWTRIX NG |
| `lib/gfx/fonts/flags.txt` | flags of both sizes, made of shapes; the format is described in the file |

`python3 tools/emoji_fontgen.py` writes from them `lib/gfx/emoji-keys.h`, the two font headers and the emoji
data in `devices/tc002/awtrix/bcp.ax`. Both emoji files have to draw the same emoji.

To add an emoji, draw it in both files (a line `@ <code points in hex> <name>`, then the rows, one character per
pixel) and run the generator. To add a flag, add a line to `flags.txt`.
