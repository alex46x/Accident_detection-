#pragma once

#include <Arduino.h>

struct ImuReading {
    float accelX;   // m/s^2
    float accelY;   // m/s^2
    float accelZ;   // m/s^2
    float gyroX;    // rad/s
    float gyroY;    // rad/s
    float gyroZ;    // rad/s
    float tempC;    // deg C
    uint32_t timestampMs;
    bool valid;
};

class Mpu6050Driver {
public:
    bool begin(uint8_t address = 0x68);
    bool read(ImuReading& out);
    bool isHealthy() const { return _initialized; }

private:
    bool _initialized = false;
};
