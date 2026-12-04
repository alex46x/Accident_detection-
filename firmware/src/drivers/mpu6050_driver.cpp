#include "mpu6050_driver.h"

#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>

namespace {
Adafruit_MPU6050 mpu;
}

bool Mpu6050Driver::begin(uint8_t address) {
    _initialized = mpu.begin(address, &Wire);
    if (!_initialized) {
        return false;
    }

    // +/- 16G range required for impact detection without saturating at 2G
    mpu.setAccelerometerRange(MPU6050_RANGE_16_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
    return true;
}

bool Mpu6050Driver::read(ImuReading& out) {
    if (!_initialized) {
        out.valid = false;
        return false;
    }

    sensors_event_t a, g, temp;
    if (!mpu.getEvent(&a, &g, &temp)) {
        out.valid = false;
        return false;
    }

    out.accelX = a.acceleration.x;
    out.accelY = a.acceleration.y;
    out.accelZ = a.acceleration.z;
    out.gyroX = g.gyro.x;
    out.gyroY = g.gyro.y;
    out.gyroZ = g.gyro.z;
    out.tempC = temp.temperature;
    out.timestampMs = millis();
    out.valid = true;
    return true;
}
