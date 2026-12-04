#pragma once

#include <cstdint>

enum class SystemState {
    NORMAL,
    CONFIRMATION,
    EMERGENCY,
    CANCELLED,
    MANUAL_SOS
};

enum class TriggerReason {
    NONE,
    HIGH_IMPACT,
    ABNORMAL_MOTION,
    ROLLOVER,
    SUDDEN_DECEL_MOTION,
    IMPACT_STATIONARY,
    MANUAL_SOS
};

enum class DriverResponse {
    PENDING,
    CANCELLED_BY_DRIVER,
    NO_RESPONSE_CONFIRMED,
    MANUAL_SOS
};

struct AccidentEvent {
    char eventId[32];
    char deviceId[24];
    SystemState state;
    TriggerReason reason;
    DriverResponse response;
    uint32_t timestampMs;
    double latitude;
    double longitude;
    bool gpsValid;
    double speedKmh;
    float impactG;
    float tiltDeg;
    float gyroDegS;
    float heartRateBpm;
    bool mq3Warning;
};
