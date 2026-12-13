# Test doubles of the AWTRIX NG script API for tools/tc002_awtrix_test.py, which renames the calls of the
# app to them
# (c) 2025 Honza Skýpala
# WTFPL license applies

# the runner imports json and string before this file

class TState
    var now, ms, frame, texts, battery, sounds, rotation_paused, store, requests, checks, failures

    def init()
        self.frame = []
        for i : 0 .. 831 self.frame.push(0) end
        self.reset()
    end

    def reset()
        self.now = 1765000000
        self.ms = 100000
        self.texts = []
        self.battery = nil
        self.sounds = []
        self.rotation_paused = false
        self.store = {}
        self.requests = []
    end
end

var T = TState()
T.checks = 0
T.failures = 0

def t_check(ok, what)
    T.checks += 1
    if !ok
        T.failures += 1
        if T.failures <= 12 log("@TAG@ FAIL " + what) end
    end
end

# ---- Time, settings, hardware ----

def t_epoch_ms() return T.now < 0 ? -1 : T.now * 1000 end
def t_now_ms() return T.ms end

class TStore
    def get(key, default) return T.store.find(key, default) end
    def set(key, value) T.store[key] = value end
end
var t_store = TStore()

class TSound
    def can(kind) return true end
    def play(what) T.sounds.push(what["rtttl"]) end
end
var t_sound = TSound()

class TSensor
    def battery() return T.battery end
end
var t_sensor = TSensor()

class TRotation
    def pause() T.rotation_paused = true end
end
var t_rotation = TRotation()

# ---- HTTP: requests wait until the test answers them ----

class THttp
    def get(url, on_answer, options) T.requests.push([url, on_answer, options]) end
end
var t_http = THttp()

def t_answer(status, body)
    var request = T.requests[0]
    T.requests.remove(0)
    request[1](body, status)
end

# ---- Drawing into an RGB565 frame ----

def t_clear()
    for i : 0 .. 831 T.frame[i] = 0 end
    T.texts = []
end

def t_rect_fill(x, y, w, h, c)
    var color = ((c >> 19) << 11) | (((c >> 10) & 63) << 5) | ((c >> 3) & 31)
    for yy : y .. y + h - 1
        if yy < 0 || yy > 15 continue end
        for xx : x .. x + w - 1
            if xx >= 0 && xx < 52 T.frame[yy * 52 + xx] = color end
        end
    end
end

def t_pixel(x, y, c) t_rect_fill(x, y, 1, 1, c) end
def t_text(x, y, s, c) T.texts.push(["text", x, y, s, c]) end
def t_scroll_text(x, y, w, s, c, options) T.texts.push(["scroll", x, y, s, c]) end
def t_text_ink_width(s) return size(s) * 4 end
def t_text_width(s) return size(s) * 4 end
def t_font(name) end
def t_width() return 52 end
def t_height() return 16 end

# The frame in the format of the native reference: x,y,width,rgb565; of the lit runs
def t_encode()
    var s = ""
    for y : 0 .. 15
        var x = 0
        while x < 52
            var color = T.frame[y * 52 + x]
            var run = x + 1
            while run < 52 && T.frame[y * 52 + run] == color run += 1 end
            if color != 0 s += string.format("%d,%d,%d,%x;", x, y, run - x, color) end
            x = run
        end
    end
    return s
end
