# Behaviour tests of the BCP Clock AWTRIX app, run by tools/tc002_awtrix_test.py after the app and stubs.be
# (c) 2025 Honza Skýpala
# WTFPL license applies

def t_app(settings)
    T.reset()
    if settings != nil
        for key : settings.keys() T.store[key] = settings[key] end
    end
    var app = BcpClock()
    app.on_show()
    return app
end

var T_OVERVIEW = '{"name":"Test GT","status":{"started":true,"ended":false,"currentRound":2,"numberOfRounds":5}}'
var T_TIMER = '{"timerLength":3600,"startTime":"2025-12-06T05:00:00Z","endTime":"2025-12-06T06:00:00Z",' +
              '"timerPaused":false}'
var T_END = 1765000800    # 2025-12-06T06:00:00Z

# An app with a round running, fetched through the stubbed API; now is remaining seconds before its end
def t_bcp_app(remaining, settings)
    var all = {"event": "abc"}
    if settings != nil
        for key : settings.keys() all[key] = settings[key] end
    end
    var app = t_app(all)
    T.now = T_END - remaining
    app.loop()
    t_answer(200, T_OVERVIEW)
    t_answer(200, T_TIMER)
    return app
end

def t_tick(app, seconds)
    T.now += seconds
    T.ms += seconds * 1000
    app.loop()
end

def t_texts()
    var s = ""
    for item : T.texts s += item[3] + "|" end
    return s
end

def t_test_times()
    var cases = [["10:00", 600], ["0:00", 0], ["-1:30", -90], ["5", 300], ["1.30", 90], ["1:00:00", 3600],
                 [" 2:05 ", 125], ["", 0]]
    for c : cases t_check(time_to_seconds(c[0]) == c[1], "time_to_seconds '" + c[0] + "'") end
end

def t_test_event_id()
    t_check(parse_event_id("https://www.bestcoastpairings.com/event/AbC-1_2?x=1") == "AbC-1_2", "id from URL")
    t_check(parse_event_id("https://www.bestcoastpairings.com/event/AbC/roster") == "AbC", "id before /")
    t_check(parse_event_id(" AbC123 ") == "AbC123", "plain id")
    t_check(is_event_id_valid("AbC-1_2"), "valid id")
    t_check(!is_event_id_valid(""), "empty id")
    t_check(!is_event_id_valid("a b"), "id with a space")
    t_check(!is_event_id_valid("a/b"), "id with a slash")
end

def t_test_fetch()
    var app = t_app({"event": "https://www.bestcoastpairings.com/event/abc"})
    t_check(app.screen() == "splash", "splash before the first answer")
    T.now = T_END - 1000
    app.loop()
    t_check(size(T.requests) == 1, "one request")
    t_check(T.requests[0][0] == "https://newprod-api.bestcoastpairings.com/v2/events/abc", "event URL")
    t_check(T.requests[0][2]["headers"]["client-id"] == "web-app", "client-id header")
    t_answer(200, T_OVERVIEW)
    t_check(size(T.requests) == 1 && string.find(T.requests[0][0], "/v1/events/abc/timer?round=2") > 0, "timer URL")
    t_answer(200, T_TIMER)
    t_check(app.screen() == "countdown", "countdown after both answers")
    t_check(app.end_epoch == T_END && app.timer_length == 3600 && !app.paused, "timer values")
    t_check(app.event_name == "Test GT" && app.current_round == 2 && app.rounds == 5, "event values")
    t_check(app.failures == 0, "no failures")

    t_tick(app, 59)
    t_check(size(T.requests) == 0, "no refresh after 59 s")
    t_tick(app, 1)
    t_check(size(T.requests) == 1, "refresh after 60 s")
    t_answer(200, T_OVERVIEW)
    t_answer(500, nil)
    t_check(app.end_epoch == T_END && app.screen() == "countdown", "timer kept on an error")
    t_check(app.failures == 0, "a failed timer request keeps the failure count clear")

    t_tick(app, 60)
    t_answer(200, T_OVERVIEW)
    t_answer(200, '{"timerLength":3600,"startTime":"2025-12-06T05:00:00Z","endTime":"2025-12-06T06:00:00Z",' +
                  '"timerPaused":true,"pausedTimeRemaining":1234}')
    t_check(app.paused && app.paused_remaining == 1234, "paused timer")

    t_tick(app, 60)
    t_answer(200, string.replace(T_OVERVIEW, '"currentRound":2', '"currentRound":3'))
    t_check(app.timer_length == 0, "new round clears the timer")
    t_answer(200, "{}")
    t_check(app.screen() == "round", "round without timer")

    t_tick(app, 60)
    t_answer(200, string.replace(T_OVERVIEW, '"ended":false', '"ended":true'))
    t_check(size(T.requests) == 0 && app.screen() == "name", "ended event shows the name")

    t_tick(app, 60)
    t_answer(200, string.replace(T_OVERVIEW, '"started":true', '"started":false'))
    t_check(app.screen() == "name", "event not started shows the name")

    t_tick(app, 60)
    t_answer(404, nil)
    t_check(app.screen() == "invalid", "404 means invalid ID")

    app = t_bcp_app(1000, nil)
    t_tick(app, 60)
    t_answer(200, T_OVERVIEW)
    t_answer(404, nil)
    t_check(app.timer_length == 0, "404 of the timer clears it")

    app = t_app({"event": "abc"})
    for i : 1 .. 4
        t_tick(app, 60)
        t_answer(500, nil)
    end
    t_check(app.failures == 4 && app.screen() == "splash", "failures counted, still splash")

    app = t_app({"event": "abc"})
    app.loop()
    var late = T.requests[0]
    T.requests.remove(0)
    t_tick(app, 44)
    t_check(app.fetching && app.failures == 0, "waits for the answer")
    t_tick(app, 2)
    t_check(!app.fetching && app.failures == 1, "gives up without an answer")
    late[1](T_OVERVIEW, 200)
    t_check(app.id_state == 0 && size(T.requests) == 0, "late answer ignored")

    app = t_app({})
    app.loop()
    t_check(app.screen() == "config" && size(T.requests) == 1, "no event, only the address is asked for")
    t_check(T.requests[0][0] == "http://127.0.0.1/api/v1/device", "address request")
    t_clear()
    app.draw()
    t_check(string.find(t_texts(), "Set the event at the web page of the clock") == 0, "unknown address")
    t_answer(200, '{"ipAddress":"10.0.0.7"}')
    t_clear()
    app.draw()
    t_check(string.find(t_texts(), "Set the event at http://10.0.0.7 - Apps, BCP Clock") == 0, "address shown")
    t_tick(app, 30)
    t_check(size(T.requests) == 0, "address not asked for again at once")
end

def t_test_modes()
    var app = t_app({"event": "abc"})
    t_check(app.mode == 0 && !app.entered, "starts in BCP mode, not entered")
    t_check(T.rotation_paused, "rotation paused on show")
    t_check(app.on_button_event("right", "press") == false, "buttons not taken when not entered")
    t_check(app.on_knob("left") == false && app.on_knob("right") == false, "turning is never taken")

    t_check(app.on_knob("press"), "press taken")
    app.on_knob("release")
    t_check(app.mode == 0, "short press does nothing when not entered")

    app.on_knob("press")
    app.on_knob("long")
    app.on_knob("release")
    t_check(app.entered && app.mode == 0, "long press enters")
    t_check(app.on_button_event("left", "press"), "buttons taken when entered")

    app.on_knob("press")
    app.on_knob("release")
    t_check(app.mode == 1 && T.store["mode"] == 1, "short press switches the mode")
    t_clear()
    app.draw()
    t_check(string.find(t_texts(), "Offline") == 0, "mode name shown")
    T.ms += 5000
    app.draw()
    t_check(size(T.texts) == 0, "mode name ends after 5 s")

    app.on_knob("press")
    app.on_knob("release")
    t_check(app.mode == 2, "then chess clock")
    app.on_knob("press")
    app.on_knob("release")
    t_check(app.mode == 0 && app.last_fetch == nil, "back to BCP mode with a refresh")

    app.on_knob("press")
    app.on_knob("long")
    app.on_knob("release")
    t_check(!app.entered, "long press leaves")
    app.on_knob("press")
    app.on_knob("long")
    app.on_hide()
    t_check(!app.entered, "hiding leaves")

    t_check(t_app({"mode": 2}).mode == 2, "mode restored")
    t_check(t_app({"mode": 7}).mode == 0, "unknown mode ignored")

    app = t_app({"stay": false})
    t_check(!T.rotation_paused, "rotation runs without stay")
end

def t_enter(app)
    app.on_knob("press")
    app.on_knob("long")
    app.on_knob("release")
end

def t_press(app, button)
    app.on_button_event(button, "press")
    app.on_button_event(button, "release")
end

def t_test_bcp_buttons()
    var app = t_bcp_app(1000, nil)
    t_enter(app)
    t_press(app, "left")
    t_check(size(T.requests) == 0 && app.screen() != "settings", "left does nothing in BCP mode")
    var shown = app.screen()
    t_press(app, "select")
    t_check(app.screen() == "settings" && size(T.requests) == 1, "middle shows the address of the settings")
    t_answer(200, '{"ipAddress":"10.0.0.7"}')
    t_clear()
    app.draw()
    t_check(string.find(t_texts(), "Settings at http://10.0.0.7 - Apps, BCP Clock") == 0, "settings address")
    t_press(app, "select")
    t_check(app.screen() == shown, "middle again goes back")
    t_press(app, "select")
    T.ms += 60000
    t_check(app.screen() == shown, "the address ends after a minute")
    t_press(app, "select")
    t_enter(app)
    t_check(!app.entered && app.screen() == shown, "leaving ends the address")
    t_enter(app)
    t_press(app, "right")
    t_check(size(T.requests) == 1, "right refreshes")
    t_press(app, "right")
    t_check(size(T.requests) == 1, "no second request while one runs")
end

def t_test_offline()
    var app = t_app({"mode": 1, "offline": "10:00"})
    t_enter(app)
    t_check(app.screen() == "countdown", "offline countdown shown")
    t_press(app, "select")
    t_check(app.offline[0] == 0, "middle does nothing when reset")
    t_press(app, "right")
    t_check(app.offline[0] == 1 && app.offline[1] == T.now + 600, "right starts")
    t_press(app, "left")
    t_check(app.offline[0] == 1, "no reset while running")
    t_tick(app, 100)
    t_press(app, "select")
    t_check(app.offline[0] == 2 && app.offline[2] == 500, "middle pauses")
    t_tick(app, 100)
    t_press(app, "right")
    t_check(app.offline[0] == 1 && app.offline[1] == T.now + 500, "right resumes")
    t_press(app, "select")
    t_press(app, "left")
    t_check(app.offline[0] == 0 && app.offline[2] == 600, "left resets")

    t_press(app, "right")
    var again = BcpClock()
    t_check(again.offline[0] == 1 && again.offline[1] == app.offline[1], "running countdown restored")
    T.store["offline"] = "20:00"
    t_check(BcpClock().offline[1] == app.offline[1], "running countdown keeps its end with a new length")
    t_press(app, "select")
    t_press(app, "left")
    t_check(app.offline[2] == 1200, "reset takes the new length")
    T.store["offline"] = "30:00"
    t_check(BcpClock().offline[2] == 1800, "reset countdown takes a new length")

    T.now = -1
    var before = app.offline[0]
    t_press(app, "right")
    t_check(app.offline[0] == before && app.screen() == "splash", "nothing starts without the time")
end

def t_test_chess()
    var app = t_app({"mode": 2, "chess": "20:00"})
    t_enter(app)
    t_check(app.chess_active == -1 && app.chess[0][2] == 600 && app.chess[1][2] == 600, "each player has half")
    t_press(app, "select")
    t_check(app.chess_active == -1, "middle does nothing when reset")
    t_press(app, "right")
    t_check(app.chess_active == 0 && app.chess[0][0] == 1 && app.chess[1][0] == 0, "right starts the first player")
    t_tick(app, 60)
    t_press(app, "right")
    t_check(app.chess[0][1] == T.now + 540, "right again changes nothing")
    t_press(app, "left")
    t_check(app.chess_active == 1 && app.chess[0][0] == 2 && app.chess[0][2] == 540 && app.chess[1][0] == 1,
            "left passes the turn")
    t_tick(app, 30)
    t_press(app, "select")
    t_check(app.chess[1][0] == 2 && app.chess[1][2] == 570, "middle pauses")
    var again = BcpClock()
    t_check(again.chess_active == 1 && again.chess[1][2] == 570 && again.chess[0][2] == 540, "state restored")
    t_press(app, "select")
    t_check(app.chess_active == -1 && app.chess[0][2] == 600 && app.chess[1][0] == 0, "middle again resets")
end

def t_test_signals()
    var app = t_bcp_app(602, nil)
    t_tick(app, 0)
    t_check(size(T.sounds) == 0, "no sound at the first look")
    t_tick(app, 1)
    t_check(size(T.sounds) == 0, "no sound above the threshold")
    t_tick(app, 1)
    t_check(size(T.sounds) == 1 && T.sounds[0][0] == "y", "one signal at yellow")
    t_tick(app, 1)
    t_check(size(T.sounds) == 1, "only once")
    T.now = T_END - 1
    app.loop()
    T.now = T_END
    app.loop()
    t_check(size(T.sounds) == 2 && T.sounds[1][0] == "r", "signal at red")

    app = t_bcp_app(300, nil)
    t_tick(app, 1)
    t_check(size(T.sounds) == 0, "no sound when joining below a threshold")

    app = t_bcp_app(601, {"beep": false})
    t_tick(app, 0)
    t_tick(app, 1)
    t_check(size(T.sounds) == 0, "signals can be off")

    app = t_app({"mode": 1, "offline": "10:01"})
    t_enter(app)
    t_press(app, "right")
    app.loop()
    t_tick(app, 1)
    t_check(size(T.sounds) == 1, "offline countdown signals")
end

def t_test_alerts()
    var app = t_app({"mode": 1})
    var levels = [[100, 0], [29, 0], [28, 1], [30, 1], [31, 0], [16, 2], [18, 2], [19, 1], [16, 2], [100, 0]]
    for level : levels
        T.battery = level[0]
        app.update_battery()
        t_check(app.battery_level == level[1], "battery " + str(level[0]) + " -> " + str(app.battery_level))
    end

    T.battery = 10
    app.update_battery()
    T.ms = 0
    t_clear()
    app.draw()
    t_check(T.frame[0] == 0xF800, "low battery indicator")
    T.ms = 1000
    app.draw()
    t_check(T.frame[0] == 0, "indicator blinks")
    T.ms = 5000
    app.draw()
    t_check(T.frame[2 * 52 + 3] == 0xFFFF && T.frame[4 * 52 + 4] == 0xF800, "battery icon")

    app = t_app({"event": "abc"})
    app.failures = 1
    T.ms = 0
    app.draw()
    t_check(T.frame[0] == 0xF81F, "BCP indicator after a failure")
    T.ms = 5000
    app.draw()
    t_check(t_texts() == "BCP Clock|", "no icon below four failures")
    app.failures = 4
    app.draw()
    t_check(T.frame[2 * 52 + 31] == 0xF81F, "BCP icon")

    app = t_app({"mode": 1})
    t_enter(app)
    T.ms = 0
    app.draw()
    t_check(T.frame[0] == 0x0300, "badge of entered")
end

def t_test_screens()
    var app = t_app({})
    app.draw()
    t_check(string.find(t_texts(), "Set the event") == 0, "asks for the event")
    app = t_app({"event": "a b"})
    app.draw()
    t_check(string.find(t_texts(), "Invalid event ID") == 0, "invalid ID message")
    app = t_bcp_app(1000, nil)
    app.started = false
    app.draw()
    t_check(t_texts() == "Test GT|", "event name scrolls")
    app.started = true
    app.timer_length = 0
    app.draw()
    t_check(t_texts() == "Round 2|", "round number")
end

# Parts of a split name as text: texts as they are, an emoji as "<width>"
def t_parts(name)
    var line = ""
    for part : split_name(name)
        line += type(part) == "string" ? part + "|" : "<" + str(part[0]) + ">|"
    end
    return line
end

def t_test_emoji()
    t_check(t_parts("Test GT") == "Test GT|", "name without emoji")
    t_check(t_parts("Dumpster 🔥 GT") == "Dumpster |<9>| GT|", "emoji in the text")
    t_check(t_parts("⚔️Liga 🎅🏻") == "<9>|Liga |<9>|", "selector and skin tone")
    t_check(t_parts("🇨🇿🇩🇪") == "<12>|<12>|", "flags")
    t_check(t_parts("🏴‍☠️!") == "<9>|!|", "joined sequence")
    t_check(t_parts("a🫠b") == "ab|", "emoji without a drawing left out")
    t_check(t_parts("🇬🇱 x") == "GL x|", "flag without a drawing as letters")
    t_check(t_parts("🇵🇷🇺🇸") == "PR|<12>|", "flag without a drawing does not shift the next one")
    t_check(t_parts("Příbor ™") == "Příbor |<11>|", "accents kept")
    t_check(t_parts("⏰ 1️⃣‼ kolo") == " 1 kolo|", "symbols AWTRIX cannot draw left out")
    t_check(t_parts("5€ – Łódź, Ωmega") == "5€ – Łódź, Ωmega|", "characters AWTRIX draws kept")
    t_check(t_parts("Honza’s „GT“ ‘23…") == "Honza's \"GT\" '23...|", "typographic characters as plain ones")

    var app = t_bcp_app(1000, nil)
    app.started = false
    app.event_name = "🫠 Test"
    app.draw()
    t_check(t_texts() == " Test|", "plain name left to AWTRIX")

    app.event_name = "GT 🔥"               # 12 + 10 px: stands centred
    app.draw()
    t_check(T.texts[0][0] == "text" && T.texts[0][1] == 15 && T.texts[0][3] == "GT ", "short name centred")
    t_check(T.frame[6 * 52 + 27 + 3] != 0, "emoji pixels")

    app.event_name = "A long event name 🔥"   # 72 + 10 px: scrolls
    T.ms = 100000
    app.draw()
    t_check(T.texts[0][1] == 0, "long name starts at the left")
    T.ms = 100000 + 1000 + 500
    app.draw()
    t_check(T.texts[0][1] == -5, "one pixel per 100 ms after the hold")
    T.ms = 100000 + 1000 + 9800              # a whole loop of 82 + 16 px
    app.draw()
    t_check(T.texts[0][1] == 0, "name repeats")
end

var T_GROUPS = [t_test_times, t_test_event_id, t_test_fetch, t_test_modes, t_test_bcp_buttons, t_test_offline,
                t_test_chess, t_test_signals, t_test_alerts, t_test_screens,
                t_test_emoji]
