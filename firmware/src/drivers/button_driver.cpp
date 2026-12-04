#include "button_driver.h"

void ButtonDriver::begin(int pin, uint32_t debounceMs, uint32_t longPressMs) {
    _pin = pin;
    _debounceMs = debounceMs;
    _longPressMs = longPressMs;
    pinMode(_pin, INPUT_PULLUP);
    _lastRawState = digitalRead(_pin);
    _stableState = _lastRawState;
}

ButtonEvent ButtonDriver::update() {
    if (_pin < 0) return ButtonEvent::NONE;

    const uint32_t now = millis();
    const bool raw = digitalRead(_pin);

    if (raw != _lastRawState) {
        _lastDebounceMs = now;
        _lastRawState = raw;
    }

    if ((now - _lastDebounceMs) >= _debounceMs && raw != _stableState) {
        _stableState = raw;
        if (_stableState == LOW) {
            _pressStartMs = now;
            _longPressFired = false;
        } else {
            if (!_longPressFired) {
                return ButtonEvent::SHORT_PRESS;
            }
        }
    }

    if (_stableState == LOW && !_longPressFired && (now - _pressStartMs) >= _longPressMs) {
        _longPressFired = true;
        return ButtonEvent::LONG_PRESS;
    }

    return ButtonEvent::NONE;
}
