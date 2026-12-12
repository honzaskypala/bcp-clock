// Parsing of the event ID and of the Best Coast Pairings API responses
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>  // ARDUINOJSON_ENABLE_ARDUINO_STREAM
#include <time.h>

// Event ID from an ID or an event URL (".../event/<id>[/?#...]"), surrounding white space removed; "" if there is none
String parseEventId(const String& input);

// An ID that can be put into the API path: letters, digits, '-' and '_' only (BCP IDs are alphanumeric)
bool isEventIdValid(const String& id);

struct EventOverview {
    String name;
    bool started = false, ended = false;
    int numberOfRounds = 0, currentRound = 0;
};

struct TimerData {
    uint32_t timerLength = 0;  // 0 = no timer for the round
    String startTime, endTime;
    time_t startEpoch = 0, endEpoch = 0;
    bool paused = false;
    uint32_t pausedTimeRemaining = 0;
};

// Both return false on invalid JSON and leave out unchanged; parseTimer also for a timer without valid
// start and end times
bool parseOverview(const String& payload, EventOverview& out);
bool parseTimer(const String& payload, TimerData& out);   // {} = round without timer
#if ARDUINOJSON_ENABLE_ARDUINO_STREAM
// Parsed directly from an HTTP response stream, no copy of the body (not on native: ArduinoFake mocks Stream)
bool parseOverview(Stream& payload, EventOverview& out);
bool parseTimer(Stream& payload, TimerData& out);
#endif

// Result of parseIsoUtc() for a text that is not a date and time
constexpr time_t PARSE_TIME_FAILED = (time_t) -1;

// "YYYY-MM-DDTHH:MM:SSZ" to epoch, independent of the TZ setting; PARSE_TIME_FAILED if it does not parse
time_t parseIsoUtc(const char *iso);
