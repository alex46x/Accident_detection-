# SENTINEL V1.0 — Phase 1 Hardware Wiring Guide

## Bench Connections (ESP32-S3 N16R8)

| Module | Module Pin | ESP32-S3 Pin | Notes |
|---|---|---|---|
| **MPU6050** | VCC | 3V3 | Use 3.3 V only (never 5 V on I2C pull-ups) |
| **MPU6050** | GND | GND | Common ground |
| **MPU6050** | SDA | GPIO 8 | I2C0 SDA |
| **MPU6050** | SCL | GPIO 9 | I2C0 SCL |
| **NEO-6M GPS** | VCC | 3V3 (or 5V if module has 3.3V LDO) | Check module silkscreen; UART is 3.3 V |
| **NEO-6M GPS** | GND | GND | Common ground |
| **NEO-6M GPS** | TX | GPIO 17 | GPS TX → ESP32 RX1 |
| **NEO-6M GPS** | RX | GPIO 18 | GPS RX ← ESP32 TX1 |
| **Active Buzzer** | + / Signal | 3V3/5V via NPN/MOSFET | Base/Gate ← GPIO 4 via 1 kΩ resistor |
| **Active Buzzer** | - | GND (via transistor) | Common ground |
| **Push Button** | Pin 1 | GPIO 5 | Internal `INPUT_PULLUP` enabled |
| **Push Button** | Pin 2 | GND | Active LOW on press |

## USB Port Note
`platformio.ini` sets `-DARDUINO_USB_CDC_ON_BOOT=1`, so `Serial` outputs on the **USB (native)** port of the ESP32-S3 DevKit. If using the **UART** port (CP2102/CH340), change that flag to `0`.
