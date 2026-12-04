import { initializeApp } from "firebase-admin/app";
import { FieldValue, getFirestore } from "firebase-admin/firestore";
import { getDatabase } from "firebase-admin/database";
import { onDocumentCreated } from "firebase-functions/v2/firestore";
import { onValueCreated, onValueWritten } from "firebase-functions/v2/database";
import { HttpsError, onCall } from "firebase-functions/v2/https";
import {
  isDuplicateWindow,
  validateAccidentPayload,
  validateRemoteCommand,
} from "./validation";

initializeApp();

const db = getFirestore();
const rtdb = getDatabase();

export const onAccidentCreated = onDocumentCreated("accidents/{eventId}", async (event) => {
  const snap = event.data;
  if (!snap) return;

  const eventId = event.params.eventId;
  const data = snap.data() as Record<string, unknown>;
  const check = validateAccidentPayload(data);

  if (!check.valid) {
    await snap.ref.update({
      backendStatus: "INVALID",
      validationError: check.reason ?? "UNKNOWN",
      processedAt: FieldValue.serverTimestamp(),
    });
    return;
  }

  const deviceId = data.deviceId as string;
  const eventType = data.eventType as string;
  const tsMs = Number(data.timestampMs ?? 0);

  // Deduplication against the device's latest processed alert
  const latestRef = rtdb.ref(`devices/${deviceId}/latestAlert`);
  const latestSnap = await latestRef.get();
  const latest = latestSnap.val() as Record<string, unknown> | null;
  const isDup =
    latest !== null &&
    latest.eventId !== eventId &&
    latest.eventType === eventType &&
    isDuplicateWindow(Number(latest.timestampMs ?? -1), tsMs);

  await snap.ref.update({
    backendStatus: isDup ? "DUPLICATE" : "VALIDATED",
    duplicateOf: isDup ? latest?.eventId ?? null : null,
    processedAt: FieldValue.serverTimestamp(),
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
    timestamp: FieldValue.serverTimestamp(),
  });
});

export const onConfigUpdated = onValueWritten("configurations/{deviceId}", async (event) => {
  const deviceId = event.params.deviceId;
  await db.collection("auditLogs").add({
    action: "CONFIG_UPDATED",
    deviceId,
    after: event.data.after.val() ?? null,
    timestamp: FieldValue.serverTimestamp(),
  });
});

export const onCommandCreated = onValueCreated(
  "commands/{deviceId}/{commandId}",
  async (event) => {
    const { deviceId, commandId } = event.params;
    const cmd = event.data.val() as Record<string, unknown> | undefined;
    const check = validateRemoteCommand(cmd);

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
      timestamp: FieldValue.serverTimestamp(),
    });
  }
);

export const acknowledgeAccident = onCall(async (request) => {
  if (!request.auth || request.auth.token.admin !== true) {
    throw new HttpsError("permission-denied", "Admin privileges required.");
  }

  const { eventId, status } = (request.data ?? {}) as { eventId?: string; status?: string };
  if (!eventId || (status !== "ACKNOWLEDGED" && status !== "FALSE_ALARM")) {
    throw new HttpsError("invalid-argument", "Provide eventId and status (ACKNOWLEDGED | FALSE_ALARM).");
  }

  const ref = db.collection("accidents").doc(eventId);
  const doc = await ref.get();
  if (!doc.exists) {
    throw new HttpsError("not-found", "Accident event not found.");
  }

  await ref.update({
    verificationStatus: status,
    acknowledgedBy: request.auth.uid,
    acknowledgedAt: FieldValue.serverTimestamp(),
  });

  await db.collection("auditLogs").add({
    action: "ACCIDENT_VERIFIED",
    eventId,
    status,
    actorUid: request.auth.uid,
    timestamp: FieldValue.serverTimestamp(),
  });

  return { ok: true, eventId, status };
});
