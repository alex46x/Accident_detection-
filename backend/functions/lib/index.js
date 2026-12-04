"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
exports.acknowledgeAccident = exports.onCommandCreated = exports.onConfigUpdated = exports.onAccidentCreated = void 0;
const app_1 = require("firebase-admin/app");
const firestore_1 = require("firebase-admin/firestore");
const database_1 = require("firebase-admin/database");
const firestore_2 = require("firebase-functions/v2/firestore");
const database_2 = require("firebase-functions/v2/database");
const https_1 = require("firebase-functions/v2/https");
const validation_1 = require("./validation");
(0, app_1.initializeApp)();
const db = (0, firestore_1.getFirestore)();
const rtdb = (0, database_1.getDatabase)();
exports.onAccidentCreated = (0, firestore_2.onDocumentCreated)("accidents/{eventId}", async (event) => {
    const snap = event.data;
    if (!snap)
        return;
    const eventId = event.params.eventId;
    const data = snap.data();
    const check = (0, validation_1.validateAccidentPayload)(data);
    if (!check.valid) {
        await snap.ref.update({
            backendStatus: "INVALID",
            validationError: check.reason ?? "UNKNOWN",
            processedAt: firestore_1.FieldValue.serverTimestamp(),
        });
        return;
    }
    const deviceId = data.deviceId;
    const eventType = data.eventType;
    const tsMs = Number(data.timestampMs ?? 0);
    // Deduplication against the device's latest processed alert
    const latestRef = rtdb.ref(`devices/${deviceId}/latestAlert`);
    const latestSnap = await latestRef.get();
    const latest = latestSnap.val();
    const isDup = latest !== null &&
        latest.eventId !== eventId &&
        latest.eventType === eventType &&
        (0, validation_1.isDuplicateWindow)(Number(latest.timestampMs ?? -1), tsMs);
    await snap.ref.update({
        backendStatus: isDup ? "DUPLICATE" : "VALIDATED",
        duplicateOf: isDup ? latest?.eventId ?? null : null,
        processedAt: firestore_1.FieldValue.serverTimestamp(),
    });
    if (!isDup && (eventType === "EMERGENCY" || eventType === "MANUAL_SOS")) {
        await latestRef.set({
            eventId,
            eventType,
            reason: data.reason ?? "UNKNOWN",
            impact: data.impact ?? 0,
            latitude: data.latitude ?? 0,
            longitude: data.longitude ?? 0,
            gpsValid: Boolean(data.gpsValid),
            timestampMs: tsMs,
            notificationStatus: data.notificationStatus ?? "PENDING",
            verificationStatus: data.verificationStatus ?? "UNVERIFIED",
        });
    }
    await db.collection("auditLogs").add({
        action: isDup ? "ACCIDENT_DEDUPLICATED" : "ACCIDENT_VALIDATED",
        deviceId,
        eventId,
        eventType,
        timestamp: firestore_1.FieldValue.serverTimestamp(),
    });
});
exports.onConfigUpdated = (0, database_2.onValueWritten)("configurations/{deviceId}", async (event) => {
    const deviceId = event.params.deviceId;
    await db.collection("auditLogs").add({
        action: "CONFIG_UPDATED",
        deviceId,
        after: event.data.after.val() ?? null,
        timestamp: firestore_1.FieldValue.serverTimestamp(),
    });
});
exports.onCommandCreated = (0, database_2.onValueCreated)("commands/{deviceId}/{commandId}", async (event) => {
    const { deviceId, commandId } = event.params;
    const cmd = event.data.val();
    const check = (0, validation_1.validateRemoteCommand)(cmd);
    if (!check.valid) {
        await event.data.ref.update({
            status: "REJECTED_INVALID",
            rejectionReason: check.reason ?? "INVALID",
        });
    }
    await db.collection("auditLogs").add({
        action: check.valid ? "COMMAND_ISSUED" : "COMMAND_REJECTED",
        deviceId,
        commandId,
        commandType: cmd?.type ?? null,
        issuedBy: cmd?.issuedBy ?? "unknown",
        reason: check.reason ?? null,
        timestamp: firestore_1.FieldValue.serverTimestamp(),
    });
});
exports.acknowledgeAccident = (0, https_1.onCall)(async (request) => {
    if (!request.auth || request.auth.token.admin !== true) {
        throw new https_1.HttpsError("permission-denied", "Admin privileges required.");
    }
    const { eventId, status } = (request.data ?? {});
    if (!eventId || (status !== "ACKNOWLEDGED" && status !== "FALSE_ALARM")) {
        throw new https_1.HttpsError("invalid-argument", "Provide eventId and status (ACKNOWLEDGED | FALSE_ALARM).");
    }
    const ref = db.collection("accidents").doc(eventId);
    const doc = await ref.get();
    if (!doc.exists) {
        throw new https_1.HttpsError("not-found", "Accident event not found.");
    }
    await ref.update({
        verificationStatus: status,
        acknowledgedBy: request.auth.uid,
        acknowledgedAt: firestore_1.FieldValue.serverTimestamp(),
    });
    await db.collection("auditLogs").add({
        action: "ACCIDENT_VERIFIED",
        eventId,
        status,
        actorUid: request.auth.uid,
        timestamp: firestore_1.FieldValue.serverTimestamp(),
    });
    return { ok: true, eventId, status };
});
//# sourceMappingURL=index.js.map