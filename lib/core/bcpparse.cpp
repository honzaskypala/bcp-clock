// Parsing of the event ID and of the Best Coast Pairings API responses
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "bcpparse.h"
#include <ArduinoJson.h>
#include <stdlib.h>

String parseEventId(const String& input) {
    const String prefix = "event/";
    int idx = input.indexOf(prefix);
    String id = "";
    if (idx == -1) {
        id = input;
    } else {
        for (idx += prefix.length(); idx < (int) input.length(); idx++) {
            char c = input[idx];
            if (c == '?' || c == '#' || c == '/') {
                break;
            } else {
                id += c;
            }
        }
    }
    id.trim();  // a space or a line end copied together with the ID
    return id;
}

bool isEventIdValid(const String& id) {
    if (id.length() == 0) {
        return false;
    }
    for (unsigned int i = 0; i < id.length(); i++) {
        char c = id[i];
        bool allowed = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_';
        if (!allowed) {
            return false;
        }
    }
    return true;
}

template <typename TInput>
static bool parseOverviewFrom(TInput& payload, EventOverview& out) {
    JsonDocument filter;  // the v2 event response is ~6 KB, keep only the fields used
    filter["name"] = true;
    filter["status"] = true;
    JsonDocument doc;
    if (deserializeJson(doc, payload, DeserializationOption::Filter(filter))) {
        return false;
    }
    out.name = doc["name"].as<String>();
    out.started = doc["status"]["started"].as<bool>();
    out.ended = doc["status"]["ended"].as<bool>();
    out.numberOfRounds = doc["status"]["numberOfRounds"].as<int>();
    out.currentRound = doc["status"]["currentRound"].as<int>();
    return true;
}

template <typename TInput>
static bool parseTimerFrom(TInput& payload, TimerData& out) {
    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        return false;
    }
    if (!doc["timerLength"].is<int>()) {
        out = TimerData();
        return true;  // round without timer: BCP returns {}
    }
    TimerData t;
    t.timerLength = doc["timerLength"].as<int>();
    t.startTime = doc["startTime"].as<String>();
    t.startEpoch = parseIsoUtc(t.startTime.c_str());
    t.endTime = doc["endTime"].as<String>();
    t.endEpoch = parseIsoUtc(t.endTime.c_str());
    if (t.startEpoch == PARSE_TIME_FAILED || t.endEpoch == PARSE_TIME_FAILED) {
        return false;  // a timer without usable times would count down from nonsense, out stays unchanged
    }
    if (doc["timerPaused"].is<bool>()) {
        t.paused = doc["timerPaused"].as<bool>();
        if (t.paused) {
            t.pausedTimeRemaining = doc["pausedTimeRemaining"].as<int>();
        }
    }
    out = t;
    return true;
}

bool parseOverview(const String& payload, EventOverview& out) {
    return parseOverviewFrom(payload, out);
}

bool parseTimer(const String& payload, TimerData& out) {
    return parseTimerFrom(payload, out);
}

#if ARDUINOJSON_ENABLE_ARDUINO_STREAM
bool parseOverview(Stream& payload, EventOverview& out) {
    return parseOverviewFrom(payload, out);
}

bool parseTimer(Stream& payload, TimerData& out) {
    return parseTimerFrom(payload, out);
}
#endif

time_t parseIsoUtc(const char *iso) {
    struct tm t = {};
    // anything after the seconds (fraction, "Z") is ignored, as before
    if (!iso || !strptime(iso, "%Y-%m-%dT%H:%M:%S", &t)) {
        return PARSE_TIME_FAILED;
    }

    // mktime() works in local time: switch TZ to UTC for the conversion
    const char *oldTzEnv = getenv("TZ");
    String oldTz = oldTzEnv ? String(oldTzEnv) : String();
    setenv("TZ", "UTC0", 1);
    tzset();

    time_t res = mktime(&t);

    if (oldTzEnv) {
        setenv("TZ", oldTz.c_str(), 1);
    } else {
        unsetenv("TZ");
    }
    tzset();
    return res;
}
