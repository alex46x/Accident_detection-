#pragma once

#include <Arduino.h>

namespace Config {
constexpr const char* DEVICE_ID = "VEHICLE_001";
constexpr const char* FIRMWARE_VERSION = "1.0.0";

// Cloud Sync Intervals (ms)
constexpr uint32_t WIFI_RECONNECT_INTERVAL_MS = 10000;
constexpr uint32_t TELEMETRY_INTERVAL_MS = 3000;
constexpr uint32_t CONFIG_SYNC_INTERVAL_MS = 30000;
constexpr uint32_t COMMAND_POLL_INTERVAL_MS = 5000;
constexpr uint32_t TOKEN_REFRESH_INTERVAL_MS = 3000000;  // ~50 minutes

// Power & Battery Monitoring (GPIO 2 / ADC1_CH1 via voltage divider)
constexpr float BAT_DIVIDER_RATIO = 2.0f;         // e.g. 100k/100k divider for 1S Li-Ion (4.2V -> 2.1V)
constexpr float BAT_EMPTY_V = 3.30f;              // 0% backup battery threshold
constexpr float BAT_FULL_V = 4.20f;               // 100% backup battery threshold
constexpr float BAT_LOW_WARN_V = 3.50f;           // Low-battery warning
constexpr float BAT_POWER_LOSS_DROP_V = 0.35f;    // Sudden voltage drop indicating external power loss
constexpr uint32_t POWER_SAMPLE_INTERVAL_MS = 1000;

// Serial & Bus Baud Rates
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t GPS_BAUD = 9600;
constexpr uint32_t GSM_BAUD = 9600;
constexpr uint32_t I2C_FREQ_HZ = 100000;  // 100kHz standard mode for reliable breadboard wiring

// Emergency Contact (Override via Firebase config in Phase 6+)
constexpr const char* EMERGENCY_CONTACT_PRIMARY = "+8801615971641";
constexpr uint32_t GSM_POLL_INTERVAL_MS = 15000;
constexpr uint32_t GSM_AT_TIMEOUT_MS = 3000;
constexpr uint32_t GSM_SMS_TIMEOUT_MS = 15000;
constexpr uint32_t GSM_CALL_DURATION_MS = 20000;
constexpr uint8_t GSM_MAX_RETRIES = 2;

// Button Timing (ms)
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 2000;

// MAX30102 Driver Monitoring
constexpr uint32_t MAX30102_IR_FINGER_THRESHOLD = 50000;
constexpr float MAX30102_MIN_VALID_BPM = 35.0f;
constexpr float MAX30102_MAX_VALID_BPM = 200.0f;

// MQ-3 Alcohol Vapor Sensor (GPIO 1 / ADC1_CH0 via 5V->3.3V divider)
constexpr uint32_t MQ3_WARMUP_MS = 180000;        // 3 minutes heater stabilization
constexpr uint32_t MQ3_CALIBRATION_MS = 5000;     // 5 seconds clean-air baseline average
constexpr uint32_t MQ3_SAMPLE_INTERVAL_MS = 250;  // 4 Hz ADC sampling
constexpr int MQ3_WARN_DELTA_MV = 350;            // Configurable warning delta above baseline (mV)
constexpr int MQ3_FAULT_MIN_MV = 50;              // Open/short-to-GND fault threshold
constexpr int MQ3_FAULT_MAX_MV = 3250;            // Short-to-rail / missing divider fault threshold

// Telemetry Print Interval (ms)
constexpr bool DEBUG_SERIAL_DEFAULT = true;
constexpr uint32_t DIAGNOSTIC_INTERVAL_MS = 10000;  // 10s debug report
}  // namespace Config
