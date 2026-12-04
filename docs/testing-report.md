# SENTINEL V1.0 — Testing Report & Known Limitations

## 1. Automated Verification Results (Executed)

| Suite | Command | Scope | Result |
|---|---|---|---|
| **Accident Engine Simulation** | `g++ -std=c++17 ... test_accident_engine.cpp` | Pothole rejection, normal braking rejection, GPS-less extreme impact, rollover hysteresis, impact+stationary, 15 s 5-beep timeout, short-press cancel, non-erasable emergency, manual SOS | **PASS** |
| **ESP32-S3 Firmware Build** | `pio run` (`esp32-s3-devkitc-1`) | Full firmware (`SensorManager`, `AccidentEngine`, `StateManager`, `GsmManager`, `PowerManager`, `LocalStorage`, `CommunicationManager`, `esp_task_wdt`) | **PASS** |
| **Backend Validation Tests** | `npm run build && npm test` (`backend/functions`) | `validateAccidentPayload`, `isDuplicateWindow` (5 s), `validateRemoteCommand` (allowlist + expiry) | **PASS (4/4)** |
| **Admin Dashboard Build** | `npm run build` (`admin-dashboard`) | Next.js 15 App Router, TypeScript strict check, ESLint, static page generation | **PASS** |

---

## 2. Physical Hardware & Field Test Matrix (Pending Bench Execution)

> **Important:** The following physical tests require assembled hardware and a live Firebase project and have **not** been executed on physical hardware yet:

| Test | Procedure | Pass Criteria |
|---|---|---|
| **Controlled Impact** | Bench shock / drop test on padded surface | `CONFIRMATION` starts 5 beeps; no-response commits `EMERGENCY` to NVS, GSM, and Firestore. |
| **Braking & Pothole** | Hard braking & sharp single tap | Rejected by `AccidentEngine`; stays `NORMAL`. |
| **Rollover** | Tilt > 55° for > 1.5 s | Triggers `ROLLOVER` confirmation. |
| **GPS Loss** | Disconnect NEO-6M antenna / indoors | High-impact still triggers; SMS reports `GPS:UNAVAILABLE`. |
| **GSM Loss** | Remove SIM / disconnect antenna | Event saved in NVS; Firebase syncs over Wi-Fi if available. |
| **Wi-Fi Loss** | Disable Wi-Fi router | GSM SMS/Call still fire; NVS queues event and uploads on Wi-Fi recovery. |
| **Power Failure** | Unplug main 5V/12V input | `PowerManager` flags `powerLossDetected`; reboot recovers unsent NVS events. |
| **Sensor Disconnection** | Unplug MPU6050, MAX30102, or MQ-3 | Fault logged without crashing `loop()` or triggering false accident. |
| **Duplicate Prevention** | Re-upload same `eventId` / trigger within 5 s | NVS deduplicates locally; Firestore `409` & `onAccidentCreated` mark `DUPLICATE`. |
| **Long-Duration Stability** | 24-hour continuous bench soak | Zero watchdog resets, stable heap, steady RTDB `lastSeen`. |

---

## 3. Known Limitations (V1.0)
1. **Bench Thresholds:** Default `AccidentThresholds` are simulation defaults—**not** calibrated against real vehicle crash telemetry.
2. **MQ-3 & MAX30102:** MQ-3 detects relative alcohol vapor delta (not legal BAC); MAX30102 is a supporting wellness indicator (not medical-grade).
3. **SIM900A 2G Dependency:** Requires active 2G GSM coverage in the deployment region.
4. **TLS Root CA:** `FirebaseService` uses `WiFiClientSecure::setInsecure()`; pin Google Trust Services Root CA for production hardening.
5. **Single Device Scope:** Initial release targets `VEHICLE_001` (multi-device schema is already in place for future expansion).
