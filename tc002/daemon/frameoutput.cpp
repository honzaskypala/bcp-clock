// Output of 52x16 frames to the display firmware of the TC002: stock Ulanzi custom app or AWTRIX NG pushed app
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "frameoutput.h"
#include "localhttp.h"

static const uint16_t HTTP_PORT = 80;

static uint32_t rgb565ToRgb888(uint16_t c) {
    uint32_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
    return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}

// ---- Stock Ulanzi firmware: custom app ----
// POST /api/custom?name=<app> with a "db" bitmap [x, y, w, h, [0x00RRGGBB ...]]; the app is brought to the
// front once (switchDiyApp). The app is lost on reboot of the clock, every start pushes it again.

class UlanziOutput : public FrameOutput {
public:
    UlanziOutput(const std::string& host, const std::string& app) : host_(host), app_(app) {}
    const char* name() const override { return "ulanzi"; }

    bool show(const uint16_t* pixels) override {
        std::string json = "{\"draw\":[{\"db\":[0,0," + std::to_string(FRAME_WIDTH) + "," +
                           std::to_string(FRAME_HEIGHT) + ",[";
        for (int i = 0; i < FRAME_WIDTH * FRAME_HEIGHT; i++) {
            if (i) json += ',';
            json += std::to_string(rgb565ToRgb888(pixels[i]));
        }
        json += "]]}]}";
        if (httpRequest(host_, HTTP_PORT, "POST", "/api/custom?name=" + app_, json) != 200) return false;
        if (!switched_) {
            switched_ = httpRequest(host_, HTTP_PORT, "POST", "/api/switchDiyApp?name=" + app_, "") == 200;
        }
        return true;
    }

    void remove() override {
        httpRequest(host_, HTTP_PORT, "POST", "/api/custom?name=" + app_, "{}");
        switched_ = false;
    }

private:
    std::string host_, app_;
    bool switched_ = false;
};

// ---- AWTRIX NG: pushed app ----
// PUT /api/v1/apps/pushed/<app> with ["bitmap", x, y, w, h, base64 RGB888]. Full 52x16 only with the
// AWTRIX setting enlargeApps off (else pushed apps are drawn at double size). Not tested on a device yet.

static std::string encodeBase64(const std::string& data) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < data.size(); i += 3) {
        uint32_t v = (uint8_t)data[i] << 16 | (uint8_t)data[i + 1] << 8 | (uint8_t)data[i + 2];
        out += table[v >> 18 & 63];
        out += table[v >> 12 & 63];
        out += table[v >> 6 & 63];
        out += table[v & 63];
    }
    if (i < data.size()) {
        uint32_t v = (uint8_t)data[i] << 16 | (i + 1 < data.size() ? (uint8_t)data[i + 1] << 8 : 0);
        out += table[v >> 18 & 63];
        out += table[v >> 12 & 63];
        out += i + 1 < data.size() ? table[v >> 6 & 63] : '=';
        out += '=';
    }
    return out;
}

class AwtrixOutput : public FrameOutput {
public:
    AwtrixOutput(const std::string& host, const std::string& app) : host_(host), app_(app) {}
    const char* name() const override { return "awtrix"; }

    bool show(const uint16_t* pixels) override {
        std::string rgb;
        rgb.reserve(FRAME_WIDTH * FRAME_HEIGHT * 3);
        for (int i = 0; i < FRAME_WIDTH * FRAME_HEIGHT; i++) {
            uint32_t c = rgb565ToRgb888(pixels[i]);
            rgb += static_cast<char>(c >> 16);
            rgb += static_cast<char>(c >> 8 & 0xFF);
            rgb += static_cast<char>(c & 0xFF);
        }
        std::string json = "{\"draw\":[[\"bitmap\",0,0," + std::to_string(FRAME_WIDTH) + "," +
                           std::to_string(FRAME_HEIGHT) + ",\"" + encodeBase64(rgb) + "\"]]}";
        return httpRequest(host_, HTTP_PORT, "PUT", "/api/v1/apps/pushed/" + app_, json) == 200;
    }

    void remove() override {
        httpRequest(host_, HTTP_PORT, "DELETE", "/api/v1/apps/" + app_, "");
    }

private:
    std::string host_, app_;
};

// ---- Detection ----

std::unique_ptr<FrameOutput> detectFrameOutput(const std::string& host, const std::string& appName) {
    if (httpRequest(host, HTTP_PORT, "GET", "/api/v1/apps", "") == 200) {
        return std::unique_ptr<FrameOutput>(new AwtrixOutput(host, appName));
    }
    if (httpRequest(host, HTTP_PORT, "GET", "/api/customList", "") == 200) {
        return std::unique_ptr<FrameOutput>(new UlanziOutput(host, appName));
    }
    return nullptr;
}
