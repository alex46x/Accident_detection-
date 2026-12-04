export const ALLOWED_EVENT_TYPES = new Set(["EMERGENCY", "MANUAL_SOS", "CANCELLED"]);

export const ALLOWED_COMMANDS = new Set([
  "BUZZER_TEST",
  "SENSOR_DIAGNOSTICS",
  "SYNC_CONFIGURATION",
  "REQUEST_DEVICE_STATUS",
  "RESTART_DEVICE",
]);

export interface ValidationResult {
  valid: boolean;
  reason?: string;
}

export function validateAccidentPayload(data: Record<string, unknown> | undefined): ValidationResult {
  if (!data) return { valid: false, reason: "MISSING_PAYLOAD" };
  if (typeof data.deviceId !== "string" || data.deviceId.trim().length === 0) {
    return { valid: false, reason: "INVALID_DEVICE_ID" };
  }
  if (typeof data.eventType !== "string" || !ALLOWED_EVENT_TYPES.has(data.eventType)) {
    return { valid: false, reason: "INVALID_EVENT_TYPE" };
  }
  if (typeof data.impact !== "number" || !Number.isFinite(data.impact) || data.impact < 0) {
    return { valid: false, reason: "INVALID_IMPACT" };
  }
  return { valid: true };
}

export function isDuplicateWindow(
  prevTimestampMs: number | undefined,
  newTimestampMs: number | undefined,
  windowMs = 5000
): boolean {
  if (typeof prevTimestampMs !== "number" || typeof newTimestampMs !== "number") return false;
  return Math.abs(newTimestampMs - prevTimestampMs) <= windowMs;
}

export function validateRemoteCommand(
  cmd: Record<string, unknown> | undefined,
  nowMs = Date.now()
): ValidationResult {
  if (!cmd) return { valid: false, reason: "MISSING_COMMAND" };
  if (typeof cmd.type !== "string" || !ALLOWED_COMMANDS.has(cmd.type)) {
    return { valid: false, reason: "DISALLOWED_COMMAND_TYPE" };
  }
  if (typeof cmd.expiresAt === "number" && cmd.expiresAt > 0 && cmd.expiresAt < nowMs) {
    return { valid: false, reason: "COMMAND_EXPIRED" };
  }
  return { valid: true };
}
