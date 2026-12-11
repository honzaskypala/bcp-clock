// Services of the stock UI on the TC002 (sound, battery), reached through the bootstrap library inside it
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

// The stock UI keeps the audio output and the MCU with the battery for itself; the bootstrap library
// (devices/tc002/bootstrap/bcpboot.c) runs in its process and answers one-byte commands on a UNIX datagram socket.
// Without that bootstrap (older res image, firmware without the functions) nothing is heard and the battery
// stays unknown. Not thread-safe: one thread uses it.
class Tc002UiService {
public:
    Tc002UiService();
    ~Tc002UiService();
    void startAlarm();  // the stock alarm sound, repeated until stopAlarm()
    void stopAlarm();
    // Battery: requestBattery() asks, pollBattery() takes the answer when it has come (never blocks);
    // percent -1 = unknown
    void requestBattery();
    bool pollBattery(int& percent);

private:
    int fd_;
    void send(char command);
};
