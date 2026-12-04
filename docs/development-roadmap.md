# SENTINEL V1.0 — Development Roadmap

## Phase Overview

| Phase | Scope | Key Deliverable | Status |
|---|---|---|---|
| **0** | Project Planning & Pin Verification | Repo structure, `architecture.md`, `pin-mapping.md`, `development-roadmap.md` | **Done** |
| **1** | Hardware Foundation | PlatformIO setup, I2C scan, MPU6050, NEO-6M GPS, buzzer, button | **Done (Compiled, Pending Bench Test)** |
| **2** | Driver Monitoring Sensors | MAX30102 (HR), MQ-3 (alcohol), calibration, fault handling | **Done (Compiled, Pending Bench Test)** |
| **3** | Accident Detection Engine | Filtering, sensor fusion, 15s 5-beep state machine, SOS/Cancel | **Done (Compiled + Native Sim Verified)** |
| **4** | GSM Emergency System | SIM900A init, SMS, voice call, retry & failure handling | **Done (Compiled, Pending Bench Test)** |
| **5** | Power Management & Offline Storage | Battery ADC, power-loss detection, NVS event queue | **Done (Compiled, Pending Bench Test)** |
| **6** | Firebase Integration | RTDB telemetry, Firestore events, Auth, Security Rules | **Done (Compiled, Pending Cloud Config)** |
| **7** | Backend Cloud Functions | Event validation, deduplication, notification & audit logs | **Done (Built + Unit Tested)** |
| **8** | Web Admin Dashboard | Next.js App Router, Tailwind, Leaflet map, charts | **Done (Production Build Verified)** |
| **9** | Full System Integration | End-to-end hardware + GSM + Firebase + Dashboard | **Done (Full-Stack Build + Sim Verified)** |
| **10** | Final Testing & Documentation | Controlled crash/braking/rollover/loss tests, V1.0 release | **Done (V1.0 Released; Bench Tests Documented)** |

---

## Phase 1 Implementation Checklist (Next Phase)

1. Initialize PlatformIO project in `firmware/` targeting `esp32-s3-devkitc-1` (`N16R8`, 16 MB Flash, OPI PSRAM).
2. Create `firmware/include/pins.h` and `firmware/include/config.h` with verified GPIO assignments.
3. Implement non-blocking `drivers/buzzer/` (active buzzer test pattern) and `drivers/button/` (debounced short/long press).
4. Implement `drivers/mpu6050/` over I2C (GPIO 8/9) and verify raw accel/gyro readings.
5. Implement `drivers/gps/` over `UART1` (GPIO 17/18, TinyGPS++) and verify NMEA parsing.
6. Run serial validation tests for all Phase 1 peripherals and document physical bench test results.
