#include "local_storage.h"

#include <Preferences.h>
#include <cstdio>
#include <cstring>

namespace {
Preferences prefs;
constexpr const char* NVS_NS = "sentinel_store";

void slotKey(uint8_t idx, char* buf, size_t len) {
    snprintf(buf, len, "ev_%u", idx);
}
}  // namespace

bool LocalStorage::begin() {
    if (!prefs.begin(NVS_NS, false)) {
        _ready = false;
        return false;
    }
    _configVersion = prefs.getUInt("cfg_ver", 1);

    char key[12];
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        slotKey(i, key, sizeof(key));
        _slots[i] = StoredEvent{};
        if (prefs.getBytesLength(key) == sizeof(StoredEvent)) {
            prefs.getBytes(key, &_slots[i], sizeof(StoredEvent));
        }
    }
    _ready = true;
    return true;
}

bool LocalStorage::enqueue(const AccidentEvent& ev) {
    if (!_ready) return false;
    if (findById(ev.eventId) >= 0) {
        return true;  // Deduplicated
    }

    const int slot = findWriteSlot();
    if (slot < 0) {
        Serial.println("[NVS] ERROR: Queue full of unsynced emergencies!");
        return false;
    }

    _slots[slot] = StoredEvent{};
    _slots[slot].occupied = true;
    _slots[slot].cloudSynced = false;
    _slots[slot].gsmDispatched = false;
    _slots[slot].event = ev;
    saveSlot(static_cast<uint8_t>(slot));
    return true;
}

bool LocalStorage::peekPendingCloud(StoredEvent& out) const {
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].occupied && !_slots[i].cloudSynced) {
            out = _slots[i];
            return true;
        }
    }
    return false;
}

bool LocalStorage::peekPendingGsm(StoredEvent& out) const {
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].occupied && !_slots[i].gsmDispatched &&
            (_slots[i].event.state == SystemState::EMERGENCY ||
             _slots[i].event.state == SystemState::MANUAL_SOS)) {
            out = _slots[i];
            return true;
        }
    }
    return false;
}

bool LocalStorage::markCloudSynced(const char* eventId) {
    const int idx = findById(eventId);
    if (idx < 0) return false;
    _slots[idx].cloudSynced = true;
    saveSlot(static_cast<uint8_t>(idx));
    return true;
}

bool LocalStorage::markGsmDispatched(const char* eventId) {
    const int idx = findById(eventId);
    if (idx < 0) return false;
    _slots[idx].gsmDispatched = true;
    saveSlot(static_cast<uint8_t>(idx));
    return true;
}

bool LocalStorage::recordRetryAttempt(const char* eventId, uint32_t nowMs) {
    const int idx = findById(eventId);
    if (idx < 0) return false;
    _slots[idx].retryCount++;
    _slots[idx].lastAttemptMs = nowMs;
    saveSlot(static_cast<uint8_t>(idx));
    return true;
}

uint8_t LocalStorage::getOccupiedCount() const {
    uint8_t c = 0;
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].occupied) c++;
    }
    return c;
}

uint8_t LocalStorage::getPendingCloudCount() const {
    uint8_t c = 0;
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].occupied && !_slots[i].cloudSynced) c++;
    }
    return c;
}

void LocalStorage::setConfigVersion(uint32_t ver) {
    _configVersion = ver;
    if (_ready) prefs.putUInt("cfg_ver", ver);
}

void LocalStorage::clearAll() {
    if (!_ready) return;
    prefs.clear();
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        _slots[i] = StoredEvent{};
    }
    _configVersion = 1;
}

int LocalStorage::findById(const char* eventId) const {
    if (!eventId) return -1;
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].occupied && strcmp(_slots[i].event.eventId, eventId) == 0) {
            return i;
        }
    }
    return -1;
}

int LocalStorage::findWriteSlot() const {
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (!_slots[i].occupied) return i;
    }
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].cloudSynced) return i;
    }
    for (uint8_t i = 0; i < MAX_EVENTS; i++) {
        if (_slots[i].event.state == SystemState::CANCELLED) return i;
    }
    return -1;  // Never overwrite unsynced emergencies
}

void LocalStorage::saveSlot(uint8_t idx) {
    if (!_ready || idx >= MAX_EVENTS) return;
    char key[12];
    slotKey(idx, key, sizeof(key));
    prefs.putBytes(key, &_slots[idx], sizeof(StoredEvent));
}
