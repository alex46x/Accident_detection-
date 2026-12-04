#pragma once

// SENTINEL V1.0 — Verified Provisional Pin Mapping (ESP32-S3 N16R8)
// Avoids: GPIO 26-32 (SPI Flash), GPIO 35-37 (Octal PSRAM), GPIO 0/3/45/46 (Strapping)

// I2C0 (Shared: MPU6050 @ 0x68/0x69, MAX30102 @ 0x57)
constexpr int PIN_I2C_SDA = 8;
constexpr int PIN_I2C_SCL = 9;

// UART1 — NEO-6M GPS
constexpr int PIN_GPS_RX = 17;  // ESP32 RX <- GPS TX
constexpr int PIN_GPS_TX = 18;  // ESP32 TX -> GPS RX

// UART2 — SIM900A GSM (Phase 4)
constexpr int PIN_GSM_RX = 15;  // ESP32 RX <- GSM TX
constexpr int PIN_GSM_TX = 16;  // ESP32 TX -> GSM RX

// Digital I/O
constexpr int PIN_BUZZER = 4;   // Active buzzer via NPN/MOSFET driver
constexpr int PIN_BUTTON = 5;   // Emergency/Cancel button (INPUT_PULLUP, active LOW)

// ADC1 (Wi-Fi safe) — Phase 2 & 5
constexpr int PIN_MQ3_ADC = 1;  // ADC1_CH0 (via 5V->3.3V divider)
constexpr int PIN_BAT_ADC = 2;  // ADC1_CH1 (via battery divider)
