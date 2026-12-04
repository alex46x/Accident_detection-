#pragma once

#include <Arduino.h>

enum class ButtonEvent {
    NONE,
    SHORT_PRESS,
    LONG_PRESS
};

class ButtonDriver {
public:
    void begin(int pin, uint32_t debounceMs = 50, uint32_t longPressMs = 2000);
    ButtonEvent update();

private:
    int _pin = -1;
    uint32_t _debounceMs = 50;
    uint32_t _longPressMs = 2000;

    bool _lastRawState = HIGH;
    bool _stableState = HIGH;
    uint32_t _lastDebounceMs = 0;
    uint32_t _pressStartMs = 0;
    bool _longPressFired = false;
};
