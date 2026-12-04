# SENTINEL V1.0 — Phase 2 Wiring & Calibration Guide

## Additional Phase 2 Connections

| Module | Module Pin | ESP32-S3 Pin | Notes |
|---|---|---|---|
| **MAX30102** | VIN / VCC | 3V3 | 3.3 V only (shared I2C0 with MPU6050, addr `0x57`) |
| **MAX30102** | GND | GND | Common ground |
| **MAX30102** | SDA | GPIO 8 | Shared I2C0 SDA |
| **MAX30102** | SCL | GPIO 9 | Shared I2C0 SCL |
| **MQ-3** | VCC | **5V** | Heater requires 5 V (~150 mA) |
| **MQ-3** | GND | GND | Common ground |
| **MQ-3** | AO | **GPIO 1** *(via divider)* | **MANDATORY:** Use 10 kΩ (top) + 15 kΩ (bottom) voltage divider to cap 5 V → 3.0 V max |

## Calibration & Validation Notes

1. **MQ-3 Warm-Up & Baseline Calibration:**
   - On power-up, the MQ-3 enters `WARMING_UP` for `MQ3_WARMUP_MS` (default 180 s = 3 min) while the internal heater stabilizes.
   - Ensure the sensor is in **clean air** when warm-up completes; it automatically enters `CALIBRATING` for 5 s to record `baselineMv`.
   - Send `c` over the Serial Monitor (115200 baud) at any time in clean air to re-run baseline calibration.
   - `MQ3_WARN_DELTA_MV` (default `350 mV` above baseline) is a configurable vapor-detection warning threshold, **not** a Blood Alcohol Concentration (BAC) measurement.
2. **MQ-3 Fault Detection:**
   - Disconnected or shorted wiring (`< 50 mV` or `> 3250 mV` at GPIO 1) immediately sets state to `FAULT`.
3. **MAX30102 Driver Monitoring:**
   - Place a finger gently and steadily over the optical window; `IR` should rise above `50000`.
   - Readings outside `35–200 BPM` or without a recent beat (> 4 s) are rejected as `signalValid = false`.
   - Heart rate is a supporting driver-monitoring signal only, not medical-grade and never an independent crash trigger.
