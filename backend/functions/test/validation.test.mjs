import assert from "node:assert/strict";
import test from "node:test";
import {
  isDuplicateWindow,
  validateAccidentPayload,
  validateRemoteCommand,
} from "../lib/validation.js";

test("validateAccidentPayload accepts valid emergency", () => {
  const res = validateAccidentPayload({
    deviceId: "VEHICLE_001",
    eventType: "EMERGENCY",
    impact: 6.8,
  });
  assert.equal(res.valid, true);
});

test("validateAccidentPayload rejects invalid eventType or negative impact", () => {
  assert.equal(
    validateAccidentPayload({ deviceId: "VEHICLE_001", eventType: "HACK", impact: 3 }).valid,
    false
  );
  assert.equal(
    validateAccidentPayload({ deviceId: "VEHICLE_001", eventType: "EMERGENCY", impact: -1 }).valid,
    false
  );
});

test("isDuplicateWindow catches events within 5 seconds", () => {
  assert.equal(isDuplicateWindow(10000, 12500), true);
  assert.equal(isDuplicateWindow(10000, 18000), false);
});

test("validateRemoteCommand enforces allowlist and expiry", () => {
  assert.equal(validateRemoteCommand({ type: "BUZZER_TEST", expiresAt: 2000 }, 1000).valid, true);
  assert.equal(validateRemoteCommand({ type: "ENGINE_SHUTDOWN", expiresAt: 2000 }, 1000).valid, false);
  assert.equal(validateRemoteCommand({ type: "BUZZER_TEST", expiresAt: 500 }, 1000).valid, false);
});
