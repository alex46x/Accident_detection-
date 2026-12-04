#pragma once

#include <Arduino.h>

#include "drivers/gps_driver.h"
#include "drivers/max30102_driver.h"
#include "drivers/mpu6050_driver.h"
#include "drivers/mq3_driver.h"

struct SensorSnapshot {
    ImuReading imu;
    GpsData gps;
    HeartRateData heartRate;
    Mq3Data mq3;
    bool mpuHealthy;
    bool max30102Healthy;
    uint32_t capturedAtMs;
};

class SensorManager {
public:
    void begin();
    void update();
    SensorSnapshot getSnapshot() const { return _snapshot; }

    void recalibrateMq3() { _mq3.recalibrate(); }
    void setMq3WarnDeltaMv(int deltaMv) { _mq3.setWarnDeltaMv(deltaMv); }

private:
    Mpu6050Driver _mpu;
    GpsDriver _gps;
    Max30102Driver _max30102;
    Mq3Driver _mq3;

    SensorSnapshot _snapshot{};
    uint32_t _lastImuReadMs = 0;
    static constexpr uint32_t IMU_SAMPLE_INTERVAL_MS = 20;  // 50 Hz IMU polling
};
