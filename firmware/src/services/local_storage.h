#pragma once

#include <Arduino.h>

#include "system_state.h"

struct StoredEvent {
    bool occupied;
    bool cloudSynced;
    bool gsmDispatched;
    uint8_t retryCount;
    uint32_t lastAttemptMs;
    AccidentEvent event;
};

class LocalStorage {
public:
    static constexpr uint8_t MAX_EVENTS = 16;

    bool begin();
    bool enqueue(const AccidentEvent& ev);

    bool peekPendingCloud(StoredEvent& out) const;
    bool peekPendingGsm(StoredEvent& out) const;
    bool markCloudSynced(const char* eventId);
    bool markGsmDispatched(const char* eventId);
    bool recordRetryAttempt(const char* eventId, uint32_t nowMs);

    uint8_t getOccupiedCount() const;
    uint8_t getPendingCloudCount() const;

    uint32_t getConfigVersion() const { return _configVersion; }
    void setConfigVersion(uint32_t ver);
    void clearAll();

private:
    StoredEvent _slots[MAX_EVENTS]{};
    uint32_t _configVersion = 1;
    bool _ready = false;

    int findById(const char* eventId) const;
    int findWriteSlot() const;
    void saveSlot(uint8_t idx);
};
