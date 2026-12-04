#include "sensor_manager.h"

#include <Wire.h>

#include "config.h"
#include "pins.h"

void SensorManager::begin() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, Config::I2C_FREQ_HZ);

    _snapshot.mpuHealthy = (_mpu.begin(0x68) || _mpu.begin(0x69));
    Serial.printf("[MPU6050] %s\n", _snapshot.mpuHealthy ? "OK" : "FAILED");

    _gps.begin(PIN_GPS_RX, PIN_GPS_TX, Config::GPS_BAUD);
    Serial.printf("[GPS] UART1 RX=%d TX=%d @ %lu\n",
                  PIN_GPS_RX, PIN_GPS_TX, static_cast<unsigned long>(Config::GPS_BAUD));

    _snapshot.max30102Healthy = _max30102.begin();
    Serial.printf("[MAX30102] %s\n", _snapshot.max30102Healthy ? "OK" : "FAILED");

    _mq3.begin(PIN_MQ3_ADC, Config::MQ3_WARN_DELTA_MV);
    Serial.printf("[MQ3] ADC1 GPIO%d started (warmup %lus)\n",
                  PIN_MQ3_ADC, static_cast<unsigned long>(Config::MQ3_WARMUP_MS / 1000));
}

void SensorManager::update() {
    const uint32_t now = millis();

    _gps.update();
    _max30102.update();
    _mq3.update();

    if (now - _lastImuReadMs >= IMU_SAMPLE_INTERVAL_MS) {
        _lastImuReadMs = now;
        _mpu.read(_snapshot.imu);
    }

    _snapshot.gps = _gps.getData();
    _snapshot.heartRate = _max30102.getData();
    _snapshot.mq3 = _mq3.getData();
    _snapshot.capturedAtMs = now;
}
