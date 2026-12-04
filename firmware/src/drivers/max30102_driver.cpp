#include "max30102_driver.h"

#include <MAX30105.h>
#include <Wire.h>
#include <heartRate.h>

#include "config.h"

namespace {
MAX30105 particleSensor;
}

bool Max30102Driver::begin() {
    if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
        _initialized = false;
        return false;
    }

    // Standard HR configuration; 50 Hz sample rate, 4x avg
    particleSensor.setup(0x1F, 4, 2, 100, 411, 4096);
    particleSensor.setPulseAmplitudeRed(0x0A);
    particleSensor.setPulseAmplitudeGreen(0);
    _initialized = true;
    resetBeatState();
    return true;
}

void Max30102Driver::update() {
    if (!_initialized) return;

    particleSensor.check();
    while (particleSensor.available()) {
        _lastIr = particleSensor.getFIFOIR();
        particleSensor.nextSample();

        if (_lastIr < Config::MAX30102_IR_FINGER_THRESHOLD) {
            if (_fingerDetected) {
                _fingerDetected = false;
                resetBeatState();
            }
            continue;
        }

        _fingerDetected = true;
        if (checkForBeat(_lastIr)) {
            const uint32_t now = millis();
            if (_lastBeatMs > 0) {
                const uint32_t deltaMs = now - _lastBeatMs;
                const float bpm = 60.0f / (deltaMs / 1000.0f);
                if (bpm >= Config::MAX30102_MIN_VALID_BPM && bpm <= Config::MAX30102_MAX_VALID_BPM) {
                    _rates[_rateIdx] = bpm;
                    _rateIdx = (_rateIdx + 1) % AVG_SIZE;
                    if (_rateCount < AVG_SIZE) _rateCount++;

                    float sum = 0.0f;
                    for (uint8_t i = 0; i < _rateCount; i++) sum += _rates[i];
                    _bpmAvg = sum / _rateCount;
                    _signalValid = (_rateCount >= 2);
                    if (_signalValid) pushHistory(_bpmAvg);
                }
            }
            _lastBeatMs = now;
        }
    }

    if (_fingerDetected && _lastBeatMs > 0 && (millis() - _lastBeatMs > BEAT_TIMEOUT_MS)) {
        _signalValid = false;
    }
}

HeartRateData Max30102Driver::getData() const {
    HeartRateData out{};
    out.irValue = _lastIr;
    out.bpm = _bpmAvg;
    out.initialized = _initialized;
    out.fingerDetected = _fingerDetected;
    out.signalValid = _signalValid;
    out.historyCount = _histCount;

    // Copy history oldest-to-newest
    const uint8_t start = (_histCount < HISTORY_SIZE) ? 0 : _histHead;
    for (uint8_t i = 0; i < _histCount; i++) {
        out.history[i] = _history[(start + i) % HISTORY_SIZE];
    }
    return out;
}

void Max30102Driver::resetBeatState() {
    _signalValid = false;
    _lastBeatMs = 0;
    _rateIdx = 0;
    _rateCount = 0;
    _bpmAvg = 0.0f;
}

void Max30102Driver::pushHistory(float bpm) {
    _history[_histHead] = bpm;
    _histHead = (_histHead + 1) % HISTORY_SIZE;
    if (_histCount < HISTORY_SIZE) _histCount++;
}
