// Unit tests of the emoji replacement in texts (lib/core/emojitext)
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include <Arduino.h>
#include <emojitext.h>

void setUp() {}
void tearDown() {}

// In the order of the code points, as the generated table: trade mark, crossed swords, flags of Czechia and
// Germany, Santa, pirate flag, fire; keys[i] is replaced by U+E000 + i
static const EmojiKey KEYS[] = {
    {0x2122, 0}, {0x2694, 0}, {0x1F1E8, 0x1F1FF}, {0x1F1E9, 0x1F1EA}, {0x1F385, 0}, {0x1F3F4, 0x2620},
    {0x1F525, 0}
};
static const uint16_t COUNT = sizeof(KEYS) / sizeof(KEYS[0]);

static void check(const char* expected, const char* text) {
    TEST_ASSERT_EQUAL_STRING(expected, replaceEmoji(text, KEYS, COUNT).c_str());
}

static void test_plainTextUnchanged() {
    check("", "");
    check("Warhammer 40k GT", "Warhammer 40k GT");
    check("Turnaj ligy, 3. kolo — Ostrava", "Turnaj ligy, 3. kolo — Ostrava");
}

static void test_singleEmoji() {
    check("Dumpster " "\xEE\x80\x86" " Invitational", "Dumpster 🔥 Invitational");
    check("\xEE\x80\x86\xEE\x80\x86", "🔥🔥");
    check("Middle-earth" "\xEE\x80\x80", "Middle-earth™");
}

static void test_variationSelectorAndSkinToneDropped() {
    check("\xEE\x80\x81" " Liga", "⚔️ Liga");
    check("\xEE\x80\x84" "x", "🎅🏻x");
}

static void test_flags() {
    check("\xEE\x80\x82", "🇨🇿");
    check("\xEE\x80\x82\xEE\x80\x83", "🇨🇿🇩🇪");
    check("🇫🇷", "🇫🇷");      // not in the table: stays, the font draws the two letters
    check("🇨", "🇨");
    // a pair without a drawing stays whole: its second letter does not pair with the next one
    check("🇫🇨🇿🇩", "🇫🇨🇿🇩");
    check("🇵🇷" "\xEE\x80\x83", "🇵🇷🇩🇪");
}

static void test_sequences() {
    check("\xEE\x80\x85" "!", "🏴‍☠️!");
    // tag flag (not drawn) and unknown joined sequence: left as they are, their known parts are replaced
    check("🏴\U000E0067\U000E0062\U000E0077\U000E006C\U000E0073\U000E007F",
          "🏴\U000E0067\U000E0062\U000E0077\U000E006C\U000E0073\U000E007F");
    check("👨‍" "\xEE\x80\x86", "👨‍🔥");
}

static void test_privateUseAndInvalidInput() {
    check("ab", "a" "\xEE\x80\x80" "b");          // a code of the font in the text would show as an emoji
    check("\xF0\x9F", "\xF0\x9F");                // truncated sequence
    check("\x80z", "\x80z");
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_plainTextUnchanged);
    RUN_TEST(test_singleEmoji);
    RUN_TEST(test_variationSelectorAndSkinToneDropped);
    RUN_TEST(test_flags);
    RUN_TEST(test_sequences);
    RUN_TEST(test_privateUseAndInvalidInput);
    return UNITY_END();
}
