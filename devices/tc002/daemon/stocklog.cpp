// Live log of the TC002 stock UI (logcat, tag zkgui): when our app is shown or hidden, volume changes
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include "stocklog.h"

#include <Arduino.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

static const char* LOGCAT_PATH = "/bin/logcat";
static const unsigned long RESTART_MS = 5000;
static const size_t MAX_LINE = 1024;

// Lines of firmware 2.0.4 (CustomApp.cpp onEnter/onExit, HardwareControl.cpp adjustVolume)
StockLog::StockLog(const std::string& appName)
    : shownLine_("customeApp:[Custom_" + appName + "] enter"), hiddenLine_("customeApp:[Custom_" + appName + "] exit") {
    start();
}

StockLog::~StockLog() {
    stop();
}

void StockLog::start() {
    startedAt_ = millis();
    if (access(LOGCAT_PATH, X_OK) != 0) return;
    int fds[2];
    if (pipe(fds) != 0) return;
    pid_ = fork();
    if (pid_ == 0) {
#ifdef __linux__
        prctl(PR_SET_PDEATHSIG, SIGTERM);  // ends with the daemon, also when it is killed
#endif
        signal(SIGPIPE, SIG_DFL);           // the daemon ignores it; logcat must end on a closed pipe
        dup2(fds[1], STDOUT_FILENO);
        // nothing else of the daemon: an inherited listening socket of the config page would keep its port taken
        // after the daemon closed it, and the lock of the PID file would outlive the daemon
        for (int fd = 3; fd < 1024; fd++) close(fd);
        // only lines from now on (-T 1), brief format, zkgui info and above
        execl(LOGCAT_PATH, "logcat", "-T", "1", "-v", "brief", "zkgui:I", "*:S", (char*)nullptr);
        _exit(127);
    }
    close(fds[1]);
    if (pid_ < 0) {
        close(fds[0]);
        return;
    }
    fd_ = fds[0];
    fcntl(fd_, F_SETFL, O_NONBLOCK);
    fcntl(fd_, F_SETFD, FD_CLOEXEC);
}

void StockLog::stop() {
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    if (pid_ > 0) {
        kill(pid_, SIGTERM);
        waitpid(pid_, nullptr, 0);
    }
    pid_ = -1;
    buffer_.clear();
}

StockLogEvent StockLog::parseLine(const std::string& line) const {
    if (line.find(shownLine_) != std::string::npos) return STOCK_LOG_APP_SHOWN;
    if (line.find(hiddenLine_) != std::string::npos) return STOCK_LOG_APP_HIDDEN;
    if (line.find("HardwareControl: Volume adjusted") != std::string::npos) return STOCK_LOG_VOLUME;
    return STOCK_LOG_NONE;
}

StockLogEvent StockLog::next() {
    for (;;) {
        size_t end = buffer_.find('\n');
        while (end != std::string::npos) {
            std::string line = buffer_.substr(0, end);
            buffer_.erase(0, end + 1);
            StockLogEvent event = parseLine(line);
            if (event != STOCK_LOG_NONE) return event;
            end = buffer_.find('\n');
        }
        if (buffer_.size() > MAX_LINE) buffer_.clear();  // no line end in sight
        if (fd_ < 0) {
            if (millis() - startedAt_ >= RESTART_MS) start();
            return STOCK_LOG_NONE;
        }
        char chunk[512];
        ssize_t n = read(fd_, chunk, sizeof(chunk));
        if (n > 0) {
            buffer_.append(chunk, n);
            continue;
        }
        if (n == 0) {  // logcat ended: start it again a bit later
            stop();
            startedAt_ = millis();
        }
        return STOCK_LOG_NONE;
    }
}
