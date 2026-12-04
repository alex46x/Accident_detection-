#include "state_manager.h"

#include <cstdio>
#include <cstring>

StateManager::StateManager(const char* deviceId) {
    std::snprintf(_deviceId, sizeof(_deviceId), "%s", deviceId ? deviceId : "VEHICLE_001");
}

StateActions StateManager::update(uint32_t nowMs,
                                  StateButtonInput button,
                                  const DetectionResult& detection,
                                  const StateSensorContext& ctx,
                                  const AccidentThresholds& th) {
    StateActions act{};

    // Long press triggers MANUAL_SOS from any non-emergency state
    if (button == StateButtonInput::LONG_PRESS &&
        _state != SystemState::EMERGENCY &&
        _state != SystemState::MANUAL_SOS) {
        AccidentEvent sos{};
        buildEvent(sos, TriggerReason::MANUAL_SOS, detection, ctx, nowMs);
        sos.state = SystemState::MANUAL_SOS;
        sos.response = DriverResponse::MANUAL_SOS;
        pushHistory(sos);

        _state = SystemState::MANUAL_SOS;
        _stateEnteredMs = nowMs;
        act.stopBuzzer = true;
        act.startEmergencyAlert = true;
        act.eventCommitted = true;
        act.committedEvent = sos;
        return act;
    }

    switch (_state) {
        case SystemState::NORMAL:
            if (detection.triggered) {
                buildEvent(_pendingEvent, detection.reason, detection, ctx, nowMs);
                _pendingEvent.state = SystemState::CONFIRMATION;
                _pendingEvent.response = DriverResponse::PENDING;
                _state = SystemState::CONFIRMATION;
                _stateEnteredMs = nowMs;
                act.startConfirmationBeeps = true;
            }
            break;

        case SystemState::CONFIRMATION:
            if (button == StateButtonInput::SHORT_PRESS) {
                _pendingEvent.state = SystemState::CANCELLED;
                _pendingEvent.response = DriverResponse::CANCELLED_BY_DRIVER;
                pushHistory(_pendingEvent);

                _state = SystemState::CANCELLED;
                _stateEnteredMs = nowMs;
                act.stopBuzzer = true;
                act.eventCommitted = true;
                act.committedEvent = _pendingEvent;
            } else if (nowMs - _stateEnteredMs >= th.confirmationDurationMs) {
                _pendingEvent.state = SystemState::EMERGENCY;
                _pendingEvent.response = DriverResponse::NO_RESPONSE_CONFIRMED;
                pushHistory(_pendingEvent);

                _state = SystemState::EMERGENCY;
                _stateEnteredMs = nowMs;
                act.startEmergencyAlert = true;
                act.eventCommitted = true;
                act.committedEvent = _pendingEvent;
            }
            break;

        case SystemState::CANCELLED:
            if (nowMs - _stateEnteredMs >= th.cancelledCooldownMs) {
                _state = SystemState::NORMAL;
                _stateEnteredMs = nowMs;
            }
            break;

        case SystemState::EMERGENCY:
        case SystemState::MANUAL_SOS:
            // Committed emergency events cannot be silently erased by button presses
            break;
    }

    return act;
}

void StateManager::acknowledgeAndReset() {
    _state = SystemState::NORMAL;
    _stateEnteredMs = 0;
}

const AccidentEvent& StateManager::getHistoryAt(uint8_t index) const {
    const uint8_t start = (_histCount < HISTORY_CAPACITY) ? 0 : _histHead;
    const uint8_t pos = (start + index) % HISTORY_CAPACITY;
    return _history[pos];
}

void StateManager::buildEvent(AccidentEvent& ev,
                              TriggerReason reason,
                              const DetectionResult& det,
                              const StateSensorContext& ctx,
                              uint32_t nowMs) {
    ev = AccidentEvent{};
    _eventSeq++;
    std::snprintf(ev.eventId, sizeof(ev.eventId), "EVT-%lu-%lu",
                  static_cast<unsigned long>(_eventSeq),
                  static_cast<unsigned long>(nowMs));
    std::snprintf(ev.deviceId, sizeof(ev.deviceId), "%s", _deviceId);
    ev.reason = reason;
    ev.timestampMs = nowMs;
    ev.latitude = ctx.latitude;
    ev.longitude = ctx.longitude;
    ev.gpsValid = ctx.gpsValid;
    ev.speedKmh = ctx.speedKmh;
    ev.impactG = det.peakDynG;
    ev.tiltDeg = det.tiltDeg;
    ev.gyroDegS = det.gyroDegS;
    ev.heartRateBpm = ctx.heartRateValid ? ctx.heartRateBpm : 0.0f;
    ev.mq3Warning = ctx.mq3Warning;
}

void StateManager::pushHistory(const AccidentEvent& ev) {
    _history[_histHead] = ev;
    _histHead = (_histHead + 1) % HISTORY_CAPACITY;
    if (_histCount < HISTORY_CAPACITY) _histCount++;
}

const char* StateManager::stateToString(SystemState s) {
    switch (s) {
        case SystemState::NORMAL: return "NORMAL";
        case SystemState::CONFIRMATION: return "CONFIRMATION";
        case SystemState::EMERGENCY: return "EMERGENCY";
        case SystemState::CANCELLED: return "CANCELLED";
        case SystemState::MANUAL_SOS: return "MANUAL_SOS";
        default: return "UNKNOWN";
    }
}

const char* StateManager::reasonToString(TriggerReason r) {
    switch (r) {
        case TriggerReason::NONE: return "NONE";
        case TriggerReason::HIGH_IMPACT: return "HIGH_IMPACT";
        case TriggerReason::ABNORMAL_MOTION: return "ABNORMAL_MOTION";
        case TriggerReason::ROLLOVER: return "ROLLOVER";
        case TriggerReason::SUDDEN_DECEL_MOTION: return "SUDDEN_DECEL_MOTION";
        case TriggerReason::IMPACT_STATIONARY: return "IMPACT_STATIONARY";
        case TriggerReason::MANUAL_SOS: return "MANUAL_SOS";
        default: return "UNKNOWN";
    }
}
