# SENTINEL V1.0 — System Integration Report (Phase 9)

## 1. Integrated Architecture Summary
- **Core 1 (Safety-Critical):** `SensorManager` (50 Hz MPU6050, NEO-6M GPS, MAX30102, MQ-3), `PowerManager` (GPIO 2 ADC), `AccidentEngine` (5-scenario fusion), `StateManager` (15 s 5-beep workflow), `BuzzerDriver`, `ButtonDriver`, `GsmManager`/`SmsService`/`CallService`, `LocalStorage` (NVS), and 8 s hardware watchdog (`esp_task_wdt`).
- **Core 0 (Network):** `CommunicationManager` running `WifiService` + `FirebaseService` (Auth, RTDB telemetry, Firestore idempotent event upload, remote config sync, remote command polling).
- **Cloud Backend:** Firestore & RTDB security rules + Cloud Functions (`onAccidentCreated`, `onConfigUpdated`, `onCommandCreated`, `acknowledgeAccident`).
- **Admin Dashboard:** Next.js 15 App Router + TypeScript + Tailwind + Leaflet/OpenStreetMap + Firebase SDK.

## 2. End-to-End Integration Scenarios (Bench Verification Protocol)

| # | Scenario | Procedure | Expected Result |
|---|---|---|---|
| 1 | **Live Telemetry Sync** | Power ESP32-S3 with `secrets.h` & `.env.local` configured; open Dashboard Overview & GPS tabs. | `VEHICLE_001` shows `ONLINE`, live speed/GPS/HR/MQ-3/battery update every 3 s. |
| 2 | **Accident Cancellation** | Tilt MPU6050 > 55° for 1.5 s; short-press GPIO 5 during the 5 beeps. | Buzzer stops; event saved to NVS (`CANCELLED`) and synced to Firestore `accidents/` as `FALSE_ALARM`. |
| 3 | **Confirmed Emergency** | Tilt MPU6050 > 55° for 1.5 s; do not press button for 15 s. | After 5th beep, NVS saves `EMERGENCY`, SIM900A sends SMS + dials call, Firestore + Dashboard alert banner activate. |
| 4 | **Manual SOS** | Hold GPIO 5 for 2 s. | Bypasses 15 s window; immediate `MANUAL_SOS` to NVS, GSM SMS/Call, and Dashboard. |
| 5 | **Offline & Power-Loss Recovery** | Disconnect Wi-Fi, trigger `MANUAL_SOS`, power-cycle ESP32-S3, then restore Wi-Fi. | Boot log recovers NVS event; GSM dispatches if unsent; on Wi-Fi reconnect, `LocalStorage` uploads event and logs `[CLOUD] Synced`. |
| 6 | **Remote Commands** | Click `BUZZER_TEST` in Dashboard Diagnostics. | ESP32 beeps twice and patches command `status = EXECUTED`; `auditLogs` records entry. |
