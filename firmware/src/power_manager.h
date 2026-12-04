#pragma once

#include <Arduino.h>

struct PowerStatus {
    float voltage;
    uint8_t percent;
    bool lowBattery;
    bool powerLossDetected;
    bool adcFault;
};

class PowerManager {
public:
    void begin(int batAdcPin);
    void update();
    PowerStatus getStatus() const { return _status; }
    void clearPowerLossFlag() { _status.powerLossDetected = false; }

private:
    int _pin = -1;
    uint32_t _lastSampleMs = 0;
    bool _initialized = false;
    float _slowBaselineV = 0.0f;
    PowerStatus _status{};
};
