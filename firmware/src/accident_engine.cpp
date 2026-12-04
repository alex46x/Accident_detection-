#include "accident_engine.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float GRAVITY_MS2 = 9.80665f;
constexpr float RAD_TO_DEG_F = 57.2957795f;
}  // namespace

AccidentEngine::AccidentEngine(const AccidentThresholds& thresholds)
    : _th(clampThresholds(thresholds)) {}

void AccidentEngine::setThresholds(const AccidentThresholds& thresholds) {
    _th = clampThresholds(thresholds);
}

void AccidentEngine::reset() {
    _consecutiveHighImpact = 0;
    _rolloverActive = false;
    _rolloverStartMs = 0;
    _impactArmed = false;
    _stationaryStartMs = 0;
}

DetectionResult AccidentEngine::update(const EngineImuInput& imu, const EngineGpsInput& gps, uint32_t nowMs) {
    DetectionResult res{};
    if (!imu.valid) {
        return res;
    }

    if (!_filterInitialized) {
        _gx = imu.accelX;
        _gy = imu.accelY;
        _gz = imu.accelZ;
        _rollDeg = std::atan2(imu.accelY, imu.accelZ) * RAD_TO_DEG_F;
        _pitchDeg = std::atan2(-imu.accelX, std::sqrt(imu.accelY * imu.accelY + imu.accelZ * imu.accelZ)) * RAD_TO_DEG_F;
        _lastSampleMs = nowMs;
        _filterInitialized = true;
        return res;
    }

    float dt = (nowMs - _lastSampleMs) / 1000.0f;
    _lastSampleMs = nowMs;
    dt = std::max(0.005f, std::min(dt, 0.2f));

    // 1. Gravity low-pass filter & dynamic acceleration
    constexpr float GRAV_ALPHA = 0.90f;
    _gx = GRAV_ALPHA * _gx + (1.0f - GRAV_ALPHA) * imu.accelX;
    _gy = GRAV_ALPHA * _gy + (1.0f - GRAV_ALPHA) * imu.accelY;
    _gz = GRAV_ALPHA * _gz + (1.0f - GRAV_ALPHA) * imu.accelZ;

    const float dx = imu.accelX - _gx;
    const float dy = imu.accelY - _gy;
    const float dz = imu.accelZ - _gz;
    const float dynG = std::sqrt(dx * dx + dy * dy + dz * dz) / GRAVITY_MS2;

    const float gyroDegS = std::sqrt(imu.gyroX * imu.gyroX + imu.gyroY * imu.gyroY + imu.gyroZ * imu.gyroZ) * RAD_TO_DEG_F;

    // 2. Complementary filter for roll & pitch
    const float accelRoll = std::atan2(imu.accelY, imu.accelZ) * RAD_TO_DEG_F;
    const float accelPitch = std::atan2(-imu.accelX, std::sqrt(imu.accelY * imu.accelY + imu.accelZ * imu.accelZ)) * RAD_TO_DEG_F;
    _rollDeg = 0.98f * (_rollDeg + imu.gyroX * RAD_TO_DEG_F * dt) + 0.02f * accelRoll;
    _pitchDeg = 0.98f * (_pitchDeg + imu.gyroY * RAD_TO_DEG_F * dt) + 0.02f * accelPitch;
    const float tiltDeg = std::max(std::fabs(_rollDeg), std::fabs(_pitchDeg));

    res.dynG = dynG;
    res.peakDynG = dynG;
    res.tiltDeg = tiltDeg;
    res.gyroDegS = gyroDegS;

    // Scenario 1: Sudden high-impact acceleration (reject single-sample pothole without gyro)
    if (dynG >= _th.impactExtremeG) {
        res.triggered = true;
        res.reason = TriggerReason::HIGH_IMPACT;
        return res;
    }
    if (dynG >= _th.impactHighG) {
        _consecutiveHighImpact++;
        if (gyroDegS >= 80.0f || _consecutiveHighImpact >= 2) {
            res.triggered = true;
            res.reason = TriggerReason::HIGH_IMPACT;
            return res;
        }
    } else {
        _consecutiveHighImpact = 0;
    }

    // Scenario 2: Severe abnormal vehicle motion
    if (gyroDegS >= _th.gyroSevereDegS && dynG >= _th.impactModerateG) {
        res.triggered = true;
        res.reason = TriggerReason::ABNORMAL_MOTION;
        return res;
    }

    // Scenario 3: Rollover / unusual orientation with hysteresis
    if (tiltDeg >= _th.rolloverAngleDeg) {
        if (!_rolloverActive) {
            _rolloverActive = true;
            _rolloverStartMs = nowMs;
        } else if (nowMs - _rolloverStartMs >= _th.rolloverHoldMs) {
            res.triggered = true;
            res.reason = TriggerReason::ROLLOVER;
            return res;
        }
    } else if (_rolloverActive && tiltDeg < (_th.rolloverAngleDeg - _th.rolloverHystDeg)) {
        _rolloverActive = false;
    }

    // Scenario 4: Sudden GPS deceleration + abnormal motion (supporting evidence only)
    if (gps.valid) {
        if (!_hasRefSpeed || (nowMs - _refSpeedMs > _th.gpsDecelWindowMs)) {
            _refSpeedKmh = gps.speedKmh;
            _refSpeedMs = nowMs;
            _hasRefSpeed = true;
        } else {
            const double drop = _refSpeedKmh - gps.speedKmh;
            if (drop >= _th.gpsDecelKmh && (dynG >= _th.impactModerateG || gyroDegS >= 100.0f)) {
                res.triggered = true;
                res.reason = TriggerReason::SUDDEN_DECEL_MOTION;
                return res;
            }
            if (gps.speedKmh > _refSpeedKmh) {
                _refSpeedKmh = gps.speedKmh;
                _refSpeedMs = nowMs;
            }
        }
    }

    // Scenario 5: Significant impact followed by stationary conditions
    if (!_impactArmed && dynG >= _th.impactModerateG) {
        _impactArmed = true;
        _impactArmedMs = nowMs;
        _armedPeakG = dynG;
        _stationaryStartMs = 0;
    } else if (_impactArmed) {
        if (dynG > _armedPeakG) _armedPeakG = dynG;
        const uint32_t sinceImpact = nowMs - _impactArmedMs;
        if (sinceImpact >= _th.stationaryDelayMs) {
            const bool isStationary = (dynG <= _th.stationaryMaxDynG && gyroDegS <= _th.stationaryMaxGyroDegS);
            if (isStationary) {
                if (_stationaryStartMs == 0) _stationaryStartMs = nowMs;
                if (nowMs - _stationaryStartMs >= _th.stationaryHoldMs) {
                    res.triggered = true;
                    res.reason = TriggerReason::IMPACT_STATIONARY;
                    res.peakDynG = _armedPeakG;
                    _impactArmed = false;
                    return res;
                }
            } else {
                _stationaryStartMs = 0;
                if (sinceImpact > (_th.stationaryDelayMs + _th.stationaryHoldMs + 2000)) {
                    _impactArmed = false;
                }
            }
        }
    }

    return res;
}
