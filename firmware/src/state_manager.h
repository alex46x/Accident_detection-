#pragma once

#include <cstdint>

#include "accident_engine.h"
#include "system_state.h"
#include "thresholds.h"

enum class StateButtonInput {
    NONE,
    SHORT_PRESS,
    LONG_PRESS
};

struct StateSensorContext {
    double latitude;
    double longitude;
    bool gpsValid;
    double speedKmh;
    float heartRateBpm;
    bool heartRateValid;
    bool mq3Warning;
};

struct StateActions {
    bool startConfirmationBeeps;
    bool stopBuzzer;
    bool startEmergencyAlert;
    bool eventCommitted;
    AccidentEvent committedEvent;
};

class StateManager {
public:
    static constexpr uint8_t HISTORY_CAPACITY = 10;

    explicit StateManager(const char* deviceId = "VEHICLE_001");

    StateActions update(uint32_t nowMs,
                        StateButtonInput button,
                        const DetectionResult& detection,
                        const StateSensorContext& ctx,
                        const AccidentThresholds& th);

    void acknowledgeAndReset();

    SystemState getState() const { return _state; }
    const AccidentEvent& getPendingEvent() const { return _pendingEvent; }
    uint8_t getHistoryCount() const { return _histCount; }
    const AccidentEvent& getHistoryAt(uint8_t index) const;

    static const char* stateToString(SystemState s);
    static const char* reasonToString(TriggerReason r);

private:
    char _deviceId[24]{};
    SystemState _state = SystemState::NORMAL;
    uint32_t _stateEnteredMs = 0;
    uint32_t _eventSeq = 0;

    AccidentEvent _pendingEvent{};
    AccidentEvent _history[HISTORY_CAPACITY]{};
    uint8_t _histHead = 0;
    uint8_t _histCount = 0;

    void buildEvent(AccidentEvent& ev,
                    TriggerReason reason,
                    const DetectionResult& det,
                    const StateSensorContext& ctx,
                    uint32_t nowMs);
    void pushHistory(const AccidentEvent& ev);
};
