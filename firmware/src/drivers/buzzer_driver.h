#pragma once

#include <Arduino.h>

class BuzzerDriver {
public:
    void begin(int pin, bool activeHigh = true);
    void beep(uint8_t count, uint32_t onMs, uint32_t intervalMs);
    void stop();
    void update();
    bool isActive() const { return _active; }

private:
    void writePin(bool on);

    int _pin = -1;
    bool _activeHigh = true;
    bool _active = false;
    bool _pinOn = false;
    uint8_t _remaining = 0;
    uint32_t _onMs = 0;
    uint32_t _intervalMs = 0;
    uint32_t _cycleStartMs = 0;
};
