// Live log of the TC002 stock UI (logcat, tag zkgui): when our app is shown or hidden, volume changes
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <string>
#include <sys/types.h>

enum StockLogEvent {
    STOCK_LOG_NONE,
    STOCK_LOG_APP_SHOWN,     // our app came on the display
    STOCK_LOG_APP_HIDDEN,    // our app left the display (also when the user leaves it with the knob)
    STOCK_LOG_VOLUME         // −/+ changed the volume
};

// Runs `logcat` as a child (only the info lines of zkgui: our ~10 frames a second log 6 debug lines each and
// would flood it) and reads it without blocking; started again when it ends. Without logcat (a computer) it
// reports nothing.
class StockLog {
public:
    explicit StockLog(const std::string& appName);
    ~StockLog();

    // The next event read so far, STOCK_LOG_NONE when there is none
    StockLogEvent next();

private:
    std::string shownLine_;
    std::string hiddenLine_;
    int fd_ = -1;
    pid_t pid_ = -1;
    std::string buffer_;
    unsigned long startedAt_ = 0;

    void start();
    void stop();
    StockLogEvent parseLine(const std::string& line) const;
};
