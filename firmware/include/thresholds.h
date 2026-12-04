#pragma once

#include <cstdint>

// NOTE: Initial bench/simulation defaults — NOT production crash-validated.
// Tuned with safe firmware-enforced clamp bounds for remote configuration (Phase 6-8).
struct AccidentThresholds {
    float impactHighG = 4.0f;           // High impact (requires gyro or sustained check)
    float impactExtremeG = 6.5f;        // Extreme impact (triggers immediately)
    float impactModerateG = 2.5f;       // Moderate impact (for fusion with gyro/GPS/stationary)
    float gyroSevereDegS = 250.0f;      // Severe angular velocity (deg/s)
    float rolloverAngleDeg = 55.0f;     // Roll/pitch angle threshold
    float rolloverHystDeg = 10.0f;      // Hysteresis band to clear rollover timer
    uint32_t rolloverHoldMs = 1500;     // Must stay tilted >= this duration

    float gpsDecelKmh = 25.0f;          // Sudden GPS speed drop (supporting evidence)
    uint32_t gpsDecelWindowMs = 2000;   // Window for speed drop

    uint32_t stationaryDelayMs = 2000;  // Post-impact settle window
    uint32_t stationaryHoldMs = 3000;   // Stationary duration after impact
    float stationaryMaxDynG = 0.25f;    // Max dynamic G to be considered stationary
    float stationaryMaxGyroDegS = 15.0f;

    uint32_t confirmationDurationMs = 15000;  // 5 beeps @ 3s intervals = 15s
    uint32_t cancelledCooldownMs = 3000;      // Recovery before returning to NORMAL
};

inline AccidentThresholds clampThresholds(AccidentThresholds t) {
    auto clampF = [](float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); };
    auto clampU = [](uint32_t v, uint32_t lo, uint32_t hi) { return v < lo ? lo : (v > hi ? hi : v); };

    t.impactHighG = clampF(t.impactHighG, 2.5f, 12.0f);
    t.impactExtremeG = clampF(t.impactExtremeG, 4.0f, 15.0f);
    t.impactModerateG = clampF(t.impactModerateG, 1.5f, 6.0f);
    t.gyroSevereDegS = clampF(t.gyroSevereDegS, 120.0f, 500.0f);
    t.rolloverAngleDeg = clampF(t.rolloverAngleDeg, 35.0f, 80.0f);
    t.rolloverHoldMs = clampU(t.rolloverHoldMs, 500, 5000);
    t.confirmationDurationMs = clampU(t.confirmationDurationMs, 10000, 30000);
    return t;
}
