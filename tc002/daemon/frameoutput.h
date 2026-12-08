// Output of 52x16 frames to the display firmware of the TC002: stock Ulanzi custom app or AWTRIX NG pushed app
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <stdint.h>
#include <memory>
#include <string>

static const int FRAME_WIDTH = 52;
static const int FRAME_HEIGHT = 16;

class FrameOutput {
public:
    virtual ~FrameOutput() = default;
    virtual const char* name() const = 0;
    // Shows a frame of FRAME_WIDTH x FRAME_HEIGHT RGB565 pixels, row by row; false if the firmware refused it
    virtual bool show(const uint16_t* pixels) = 0;
    // Removes the app from the display firmware
    virtual void remove() = 0;
};

// Asks the firmware at host:80 which API it has; nullptr if neither answers
std::unique_ptr<FrameOutput> detectFrameOutput(const std::string& host, const std::string& appName);
