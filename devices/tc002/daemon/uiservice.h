// Services of the stock UI on the TC002 (sound), reached through the bootstrap library inside it
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

// The stock UI keeps the audio output for itself; the bootstrap library
// (devices/tc002/bootstrap/bcpboot.c) runs in its process and answers one-byte commands on a UNIX datagram socket.
// Without that bootstrap (older res image, firmware without the functions) nothing is heard. Not thread-safe:
// one thread uses it.
class Tc002UiService {
public:
    Tc002UiService();
    ~Tc002UiService();
    void startAlarm();  // the stock alarm sound, repeated until stopAlarm()
    void stopAlarm();

private:
    int fd_;
    void send(char command);
};
