#include "mq3_driver.h"

#include "config.h"

void Mq3Driver::begin(int adcPin, int warnDeltaMv) {
    _pin = adcPin;
    _warnDeltaMv = warnDeltaMv;
    analogReadResolution(12);
    analogSetPinAttenuation(_pin, ADC_11db);

    _startMs = millis();
    _state = Mq3State::WARMING_UP;
    _baselineMv = 0;
    _warningActive = false;
}

void Mq3Driver::recalibrate() {
    if (_state == Mq3State::WARMING_UP) return;
    _state = Mq3State::CALIBRATING;
    _calStartMs = millis();
    _calSumMv = 0;
    _calSamples = 0;
    _warningActive = false;
}

void Mq3Driver::update() {
    if (_pin < 0) return;

    const uint32_t now = millis();
    if (now - _lastSampleMs < Config::MQ3_SAMPLE_INTERVAL_MS) return;
    _lastSampleMs = now;

    _rawAdc = static_cast<uint16_t>(analogRead(_pin));
    _mv = analogReadMilliVolts(_pin);

    if (_mv < Config::MQ3_FAULT_MIN_MV || _mv > Config::MQ3_FAULT_MAX_MV) {
        _state = Mq3State::FAULT;
        _warningActive = false;
        return;
    }

    // Recover from transient fault into calibration if already warmed up
    if (_state == Mq3State::FAULT) {
        if (now - _startMs >= Config::MQ3_WARMUP_MS) {
            _state = Mq3State::CALIBRATING;
            _calStartMs = now;
            _calSumMv = 0;
            _calSamples = 0;
        } else {
            _state = Mq3State::WARMING_UP;
        }
    }

    if (_state == Mq3State::WARMING_UP) {
        if (now - _startMs >= Config::MQ3_WARMUP_MS) {
            _state = Mq3State::CALIBRATING;
            _calStartMs = now;
            _calSumMv = 0;
            _calSamples = 0;
        }
        return;
    }

    if (_state == Mq3State::CALIBRATING) {
        _calSumMv += _mv;
        _calSamples++;
        if (now - _calStartMs >= Config::MQ3_CALIBRATION_MS && _calSamples > 0) {
            _baselineMv = static_cast<int>(_calSumMv / _calSamples);
            _state = Mq3State::READY;
        }
        return;
    }

    // Mq3State::READY
    _warningActive = ((_mv - _baselineMv) >= _warnDeltaMv);
}

Mq3Data Mq3Driver::getData() const {
    Mq3Data out{};
    out.state = _state;
    out.rawAdc = _rawAdc;
    out.millivolts = _mv;
    out.baselineMv = _baselineMv;
    out.deltaMv = (_state == Mq3State::READY) ? (_mv - _baselineMv) : 0;
    out.warningActive = _warningActive;
    return out;
}

const char* Mq3Driver::stateToString(Mq3State state) {
    switch (state) {
        case Mq3State::WARMING_UP: return "WARMING_UP";
        case Mq3State::CALIBRATING: return "CALIBRATING";
        case Mq3State::READY: return "READY";
        case Mq3State::FAULT: return "FAULT";
        default: return "UNKNOWN";
    }
}
