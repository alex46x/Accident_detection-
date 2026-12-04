# SENTINEL V1.0 — Backend Cloud Functions & Deployment Guide

## 1. Implemented Cloud Functions (`backend/functions/src/index.ts`)
- **`onAccidentCreated`** (`accidents/{eventId}`): Validates payload (`deviceId`, `eventType`, `impact`), checks for 5-second duplicate window against `devices/{deviceId}/latestAlert`, updates `backendStatus` (`VALIDATED` / `DUPLICATE` / `INVALID`), mirrors active emergencies to RTDB `latestAlert`, and writes an `auditLogs` entry.
- **`onConfigUpdated`** (`configurations/{deviceId}`): Logs all configuration updates to Firestore `auditLogs`.
- **`onCommandCreated`** (`commands/{deviceId}/{commandId}`): Enforces the safe command allowlist (`BUZZER_TEST`, `SENSOR_DIAGNOSTICS`, `SYNC_CONFIGURATION`, `REQUEST_DEVICE_STATUS`, `RESTART_DEVICE`) and expiration; marks disallowed/expired commands `REJECTED_INVALID` and logs to `auditLogs`.
- **`acknowledgeAccident`** (`onCall`): Admin-only callable function (`request.auth.token.admin === true`) to mark an accident `ACKNOWLEDGED` or `FALSE_ALARM` with audit trail.

## 2. Deployment Steps
1. Install Firebase CLI (`npm i -g firebase-tools`) and login (`firebase login`).
2. Select your project in `backend/`: `firebase use --add`.
3. Build and deploy:
   ```powershell
   cd "d:\Uni Project\Labid_Accident_detc\backend\functions"
   npm install
   npm run build
   cd ..
   firebase deploy --only functions,database,firestore:rules
   ```
4. Assign custom claims (using a local service account key — never commit it):
   ```powershell
   $env:GOOGLE_APPLICATION_CREDENTIALS="C:\path\to\serviceAccountKey.json"
   node scripts/set-firebase-claims.mjs admin <ADMIN_UID>
   node scripts/set-firebase-claims.mjs device <DEVICE_UID> VEHICLE_001
   ```
