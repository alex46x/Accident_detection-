# SENTINEL V1.0 — System Architecture

## 1. Design Principles

1. **Local-First Safety**: Accident detection, 15s confirmation, buzzer warning, button cancellation/SOS, and local NVS persistence run independently of Wi-Fi, GSM, or Firebase.
2. **Non-Blocking Execution**: Sensor sampling and the confirmation state machine never block on network I/O or `delay()` loops.
3. **Zero Lost Events**: Confirmed emergencies and manual SOS events are written to ESP32 NVS *before* any SMS, call, or cloud upload is attempted, with unique `eventId`s for idempotent retries.
4. **Multi-Device Ready**: Data models and firmware identity use `deviceId` (initially `VEHICLE_001`) so adding vehicles later requires no schema or architectural rewrite.

---

## 2. High-Level System Flow

```text
[MPU6050 + NEO-6M + MAX30102 + MQ-3]
                 │
                 ▼
     [ESP32-S3 Accident Engine] ──(Short Press)──► CANCELLED / FALSE_ALARM
                 │                                       (logged locally + cloud)
         (Potential Impact /
          Rollover / Long Press)
                 │
                 ▼
      [15s Confirmation Window]  (5x 1s beeps @ 3s intervals; bypassed on Manual SOS)
                 │
            (No Response)
                 │
                 ▼
      [Persist Event to NVS] ──(Unique eventId)──┐
                 │                               │
        ┌────────┴────────┐                      │
        ▼                 ▼                      ▼
  [SIM900A GSM]     [Wi-Fi / Firebase]    [Retry Queue]
  SMS + Voice Call  RTDB + Firestore      (on reconnect)
                          │
                          ▼
               [Cloud Functions] ──► Validation, Dedup, Audit Log
                          │
                          ▼
               [Next.js Admin Dashboard]
```

---

## 3. Component Architecture

### A. Embedded Firmware (`firmware/`)
- **Hardware**: ESP32-S3 N16R8 (Dual-core Xtensa LX7, 16 MB Flash, 8 MB Octal PSRAM).
- **Concurrency**: `millis()`-based cooperative scheduler for deterministic local sensors/UI, or FreeRTOS tasks separating high-rate IMU/button/buzzer handling from blocking GSM AT commands and Wi-Fi/Firebase sync via thread-safe queues.
- **Core Modules** (introduced progressively in Phases 1–6):
  - `drivers/`: Thin hardware wrappers (`mpu6050`, `gps`, `max30102`, `mq3`, `gsm`, `buzzer`, `button`).
  - `sensor_manager`: Calibration, filtering, fault detection, valid-data flags.
  - `accident_engine` & `state_manager`: Sensor fusion (IMU impact + orientation + stationary check + optional GPS speed), state transitions (`NORMAL` → `CONFIRMATION` → `EMERGENCY` / `CANCELLED`).
  - `power_manager` & `local_storage`: Battery/input monitoring, NVS ring/queue for unsynced events.
  - `communication_manager` & `services/`: Wi-Fi, Firebase sync, SIM900A SMS/Call, remote command validation.

### B. Firebase Cloud Infrastructure (`backend/`)
- **Realtime Database (RTDB)**: Low-latency live state for `devices/VEHICLE_001/` (`status`, `gps`, `sensors`, `battery`, `connectivity`, `lastSeen`) and pending `commands`.
- **Cloud Firestore**: Durable records for `accidents/{eventId}`, `configurations/VEHICLE_001`, `admin/users`, and `auditLogs`.
- **Cloud Functions**: Event validation, deduplication by `eventId`, notification tracking, and admin audit logging.
- **Security**: Firebase Auth for admins, device-scoped credentials (never Admin SDK keys on device or client), strict RTDB/Firestore Security Rules.

### C. Web Admin Dashboard (`admin-dashboard/`)
- **Stack**: Next.js (App Router), TypeScript, Tailwind CSS, Firebase Web SDK, Leaflet + OpenStreetMap.
- **UI**: Dark-first, minimal, responsive. Modules: Overview, Live GPS, Sensor Charts, Accident Management, Device Config, Diagnostics, Emergency Contacts, Admin/Audit Logs.

---

## 4. Connectivity & Failure Matrix

| Wi-Fi | GSM | Behavior |
|---|---|---|
| Up | Up | Live telemetry to RTDB; emergency saved to NVS, sent via GSM (SMS+Call) and Firebase. |
| Down | Up | Local detection active; emergency saved to NVS, sent via GSM (SMS+Call); Firebase retried on reconnect. |
| Up | Down | Local detection active; emergency saved to NVS, sent to Firebase; GSM failure logged. |
| Down | Down | Local detection & 15s buzzer/button active; emergency persisted in NVS; retried when either link recovers. |
