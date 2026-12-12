// Tests of the TC002 Preferences shim and of readConfig() on top of it: thresholds stored as seconds or as text
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <unity.h>
#include <Preferences.h>
#include <config.h>

void setUp() {
    Preferences prefs;
    prefs.begin("test");
    prefs.clear();
}
void tearDown() {}

static ConfigValues readTestNs() {
    Preferences prefs;
    prefs.begin("test", true);
    return readConfig(prefs);
}

void test_type_of_a_value() {
    Preferences prefs;
    prefs.begin("test");
    prefs.putLong("number", 90);
    prefs.putString("text", "1:30");
    TEST_ASSERT_EQUAL(PT_I32, prefs.getType("number"));
    TEST_ASSERT_EQUAL(PT_STR, prefs.getType("text"));
    TEST_ASSERT_EQUAL(PT_INVALID, prefs.getType("missing"));
}

void test_thresholds_as_seconds() {
    {
        Preferences prefs;
        prefs.begin("test");
        prefs.putLong("yellow", 90);
        prefs.putLong("red", 30);
    }
    ConfigValues v = readTestNs();
    TEST_ASSERT_EQUAL(90, v.yellow);
    TEST_ASSERT_EQUAL(30, v.red);
}

void test_thresholds_as_text_of_old_releases() {
    {
        Preferences prefs;
        prefs.begin("test");
        prefs.putString("yellow", "1:30");
        prefs.putString("red", "1");
    }
    ConfigValues v = readTestNs();
    TEST_ASSERT_EQUAL(90, v.yellow);
    TEST_ASSERT_EQUAL(60, v.red);
}

void test_missing_thresholds_give_the_defaults() {
    ConfigValues v = readTestNs();
    TEST_ASSERT_EQUAL(600, v.yellow);
    TEST_ASSERT_EQUAL(0, v.red);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_type_of_a_value);
    RUN_TEST(test_thresholds_as_seconds);
    RUN_TEST(test_thresholds_as_text_of_old_releases);
    RUN_TEST(test_missing_thresholds_give_the_defaults);
    return UNITY_END();
}
