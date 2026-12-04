#include "power_manager.h"

#include <algorithm>

#include "config.h"

void PowerManager::begin(int batAdcPin) {
    _pin = batAdcPin;
    analogReadResolution(12);
    analogSetPinAttenuation(_pin, ADC_11db);
    _initialized = false;
    _lastSampleMs = 0;
}

void PowerManager::update() {
    if (_pin < 0) return;

    const uint32_t now = millis();
    if (_initialized && (now - _lastSampleMs < Config::POWER_SAMPLE_INTERVAL_MS)) {
        return;
    }
    _lastSampleMs = now;

    const int mv = analogReadMilliVolts(_pin);
    const float v = (mv / 1000.0f) * Config::BAT_DIVIDER_RATIO;

    if (mv < 100) {
        _status.adcFault = true;
        _status.voltage = 0.0f;
        _status.percent = 0;
        return;
    }
    _status.adcFault = false;

    if (!_initialized) {
        _status.voltage = v;
        _slowBaselineV = v;
        _initialized = true;
    } else {
        _status.voltage = 0.7f * _status.voltage + 0.3f * v;
        if (_slowBaselineV - _status.voltage >= Config::BAT_POWER_LOSS_DROP_V) {
            _status.powerLossDetected = true;
        }
        _slowBaselineV = 0.95f * _slowBaselineV + 0.05f * _status.voltage;
    }

    const float pct = (_status.voltage - Config::BAT_EMPTY_V) /
                      (Config::BAT_FULL_V - Config::BAT_EMPTY_V) * 100.0f;
    _status.percent = static_cast<uint8_t>(std::max(0.0f, std::min(100.0f, pct)));
    _status.lowBattery = (_status.voltage <= Config::BAT_LOW_WARN_V);
}
