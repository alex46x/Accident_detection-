# SENTINEL V1.0 — Firebase Schema & Setup Guide

## 1. Realtime Database (RTDB) Structure
- `devices/{deviceId}/`: Live state (`status`, `state`, `gps`, `sensors`, `battery`, `connectivity`, `lastSeen`).
- `configurations/{deviceId}/`: Remote config (`detectionEnabled`, `maintenanceMode`, `confirmationDuration`, `buzzerEnabled`, `impactThreshold`, `telemetryInterval`, `smsEnabled`, `callEnabled`, `emergencyContact`, `version`).
- `commands/{deviceId}/{commandId}/`: Remote commands (`commandId`, `type`, `issuedBy`, `timestamp`, `expiresAt`, `status`, `ackAt`).

## 2. Cloud Firestore Collections
- `accidents/{eventId}`: Immutable-by-device accident/SOS/cancelled records (`deviceId`, `eventType`, `reason`, `timestampMs`, `latitude`, `longitude`, `gpsValid`, `speed`, `impact`, `tiltDeg`, `heartRateBpm`, `mq3Warning`, `driverResponse`, `notificationStatus`, `verificationStatus`).
- `configurations/{deviceId}`: Configuration history/snapshots.
- `admin/users/{uid}`: Admin profiles & roles.
- `auditLogs/{logId}`: Administrative action audit trail.

## 3. Initial Firebase Setup
1. Create a Firebase project and enable **Realtime Database**, **Cloud Firestore**, and **Authentication (Email/Password)**.
2. Create a device auth user (e.g. `vehicle001@sentinel.local`) and set custom claim `{ "deviceId": "VEHICLE_001" }` (via Admin SDK/script in Phase 7).
3. Copy `firmware/include/secrets.h.example` to `firmware/include/secrets.h` and fill in your Wi-Fi SSID/password, Firebase Web API Key, RTDB URL, Project ID, and device email/password.
4. Deploy rules from `backend/`: `firebase deploy --only database,firestore:rules`.
