"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
exports.ALLOWED_COMMANDS = exports.ALLOWED_EVENT_TYPES = void 0;
exports.validateAccidentPayload = validateAccidentPayload;
exports.isDuplicateWindow = isDuplicateWindow;
exports.validateRemoteCommand = validateRemoteCommand;
exports.ALLOWED_EVENT_TYPES = new Set(["EMERGENCY", "MANUAL_SOS", "CANCELLED"]);
exports.ALLOWED_COMMANDS = new Set([
    "BUZZER_TEST",
    "SENSOR_DIAGNOSTICS",
    "SYNC_CONFIGURATION",
    "REQUEST_DEVICE_STATUS",
    "RESTART_DEVICE",
]);
function validateAccidentPayload(data) {
    if (!data)
        return { valid: false, reason: "MISSING_PAYLOAD" };
    if (typeof data.deviceId !== "string" || data.deviceId.trim().length === 0) {
        return { valid: false, reason: "INVALID_DEVICE_ID" };
    }
    if (typeof data.eventType !== "string" || !exports.ALLOWED_EVENT_TYPES.has(data.eventType)) {
        return { valid: false, reason: "INVALID_EVENT_TYPE" };
    }
    if (typeof data.impact !== "number" || !Number.isFinite(data.impact) || data.impact < 0) {
        return { valid: false, reason: "INVALID_IMPACT" };
    }
    return { valid: true };
}
function isDuplicateWindow(prevTimestampMs, newTimestampMs, windowMs = 5000) {
    if (typeof prevTimestampMs !== "number" || typeof newTimestampMs !== "number")
        return false;
    return Math.abs(newTimestampMs - prevTimestampMs) <= windowMs;
}
function validateRemoteCommand(cmd, nowMs = Date.now()) {
    if (!cmd)
        return { valid: false, reason: "MISSING_COMMAND" };
    if (typeof cmd.type !== "string" || !exports.ALLOWED_COMMANDS.has(cmd.type)) {
        return { valid: false, reason: "DISALLOWED_COMMAND_TYPE" };
    }
    if (typeof cmd.expiresAt === "number" && cmd.expiresAt > 0 && cmd.expiresAt < nowMs) {
        return { valid: false, reason: "COMMAND_EXPIRED" };
    }
    return { valid: true };
}
//# sourceMappingURL=validation.js.map