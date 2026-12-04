#include "buzzer_driver.h"

void BuzzerDriver::begin(int pin, bool activeHigh) {
    _pin = pin;
    _activeHigh = activeHigh;
    pinMode(_pin, OUTPUT);
    writePin(false);
}

void BuzzerDriver::beep(uint8_t count, uint32_t onMs, uint32_t intervalMs) {
    if (_pin < 0 || count == 0 || onMs == 0) return;
    _remaining = count;
    _onMs = onMs;
    _intervalMs = (intervalMs > onMs) ? intervalMs : onMs;
    _cycleStartMs = millis();
    _active = true;
    writePin(true);
}

void BuzzerDriver::stop() {
    _active = false;
    _remaining = 0;
    writePin(false);
}

void BuzzerDriver::update() {
    if (!_active) return;

    const uint32_t elapsed = millis() - _cycleStartMs;
    if (_pinOn && elapsed >= _onMs) {
        writePin(false);
        if (_remaining <= 1) {
            _active = false;
            _remaining = 0;
            return;
        }
    }

    if (elapsed >= _intervalMs) {
        _remaining--;
        _cycleStartMs = millis();
        writePin(true);
    }
}

void BuzzerDriver::writePin(bool on) {
    _pinOn = on;
    digitalWrite(_pin, (on == _activeHigh) ? HIGH : LOW);
}
