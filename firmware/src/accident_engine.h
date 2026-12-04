#pragma once

#include <cstdint>

#include "system_state.h"
#include "thresholds.h"

struct EngineImuInput {
    float accelX;  // m/s^2
    float accelY;
    float accelZ;
    float gyroX;   // rad/s
    float gyroY;
    float gyroZ;
    bool valid;
};

struct EngineGpsInput {
    double speedKmh;
    bool valid;
};

struct DetectionResult {
    bool triggered;
    TriggerReason reason;
    float dynG;
    float peakDynG;
    float tiltDeg;
    float gyroDegS;
};

class AccidentEngine {
public:
    explicit AccidentEngine(const AccidentThresholds& thresholds = AccidentThresholds{});

    void setThresholds(const AccidentThresholds& thresholds);
    const AccidentThresholds& getThresholds() const { return _th; }
    void reset();

    DetectionResult update(const EngineImuInput& imu, const EngineGpsInput& gps, uint32_t nowMs);

private:
    AccidentThresholds _th;

    bool _filterInitialized = false;
    uint32_t _lastSampleMs = 0;

    // Gravity estimate (m/s^2)
    float _gx = 0.0f;
    float _gy = 0.0f;
    float _gz = 9.80665f;

    // Complementary filter orientation (deg)
    float _rollDeg = 0.0f;
    float _pitchDeg = 0.0f;

    // Impact & rollover tracking
    uint8_t _consecutiveHighImpact = 0;
    bool _rolloverActive = false;
    uint32_t _rolloverStartMs = 0;

    // GPS deceleration tracking
    double _refSpeedKmh = 0.0;
    uint32_t _refSpeedMs = 0;
    bool _hasRefSpeed = false;

    // Post-impact stationary tracking
    bool _impactArmed = false;
    uint32_t _impactArmedMs = 0;
    float _armedPeakG = 0.0f;
    uint32_t _stationaryStartMs = 0;
};
