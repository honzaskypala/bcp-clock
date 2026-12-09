// TC002 bootstrap library: loaded by the stock UI loader instead of libzkgui.so, starts the BCP daemon
// (c) 2025 Honza Skýpala
// WTFPL license applies
//
// /res/etc/EasyUI.cfg points "startupLibPath" at /res/lib/libbcpboot.so. This library has the stock UI
// (/res/lib/libzkgui.so) as a DT_NEEDED dependency, so the dynamic loader brings the stock UI in with it and
// the UI loader finds everything it looks for through our handle. The only thing we add is the constructor
// below: it starts the daemon as a detached process and returns at once, so the stock UI starts as before.
//
// Contract with the daemon: it is started at most once per UI start (the UI may be restarted by init), so the
// daemon itself must make sure only one instance runs. Nothing is started when the daemon is missing or the
// file DISABLE_PATH exists: the clock then behaves exactly like the stock firmware.

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

// Overridable for the volatile boot test, which keeps everything in /tmp (-DDAEMON_PATH=...).
#ifndef DAEMON_PATH
#define DAEMON_PATH "/data/bcp/bcpd"
#endif
#ifndef DISABLE_PATH
#define DISABLE_PATH "/data/bcp/disable"
#endif

extern char **environ;

// ---- Daemon start ----

static void redirectStdio(void) {
    int fd = open("/dev/null", O_RDWR);
    if (fd < 0) return;
    dup2(fd, 0);
    dup2(fd, 1);
    dup2(fd, 2);
    if (fd > 2) close(fd);
}

// Double fork: the daemon is re-parented to init and never becomes a zombie child of the UI process.
static void startDaemon(void) {
    if (access(DISABLE_PATH, F_OK) == 0 || access(DAEMON_PATH, X_OK) != 0) return;
    pid_t child = fork();
    if (child < 0) return;
    if (child == 0) {
        setsid();
        if (fork() == 0) {
            redirectStdio();
            char *const argv[] = {DAEMON_PATH, "--from-bootstrap", 0};
            execve(DAEMON_PATH, argv, environ);
        }
        _exit(0);
    }
    waitpid(child, 0, 0);
}

__attribute__((constructor)) static void onLoad(void) {
    startDaemon();
}
