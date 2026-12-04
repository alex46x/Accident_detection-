#include "communication_manager.h"

#include <cstring>

#include "config.h"

void CommunicationManager::begin() {
    _mutex = xSemaphoreCreateMutex();
    _wifi.begin();

    // Pin network/TLS I/O to Core 0 so Core 1 (50 Hz AccidentEngine) never blocks
    xTaskCreatePinnedToCore(
        networkTaskEntry,
        "net_task",
        8192,
        this,
        1,
        nullptr,
        0);
}

void CommunicationManager::publishTelemetry(const TelemetrySnapshot& t) {
    if (!_mutex || xSemaphoreTake(_mutex, 0) != pdTRUE) return;
    _latestTelemetry = t;
    _hasTelemetry = true;
    xSemaphoreGive(_mutex);
}

void CommunicationManager::submitPendingEvent(const StoredEvent& ev) {
    if (!_mutex || xSemaphoreTake(_mutex, 0) != pdTRUE) return;
    if (!_hasPendingUpload && !_hasSyncedEvent) {
        _pendingUpload = ev;
        _hasPendingUpload = true;
    }
    xSemaphoreGive(_mutex);
}

bool CommunicationManager::popSyncedEventId(char* outId, size_t len) {
    if (!_mutex || xSemaphoreTake(_mutex, 0) != pdTRUE) return false;
    bool got = false;
    if (_hasSyncedEvent) {
        snprintf(outId, len, "%s", _syncedEventId);
        _hasSyncedEvent = false;
        got = true;
    }
    xSemaphoreGive(_mutex);
    return got;
}

bool CommunicationManager::popRemoteConfig(RemoteConfig& outCfg) {
    if (!_mutex || xSemaphoreTake(_mutex, 0) != pdTRUE) return false;
    bool got = false;
    if (_hasNewConfig) {
        outCfg = _newConfig;
        _hasNewConfig = false;
        got = true;
    }
    xSemaphoreGive(_mutex);
    return got;
}

bool CommunicationManager::popRemoteCommand(RemoteCommand& outCmd) {
    if (!_mutex || xSemaphoreTake(_mutex, 0) != pdTRUE) return false;
    bool got = false;
    if (_hasNewCommand) {
        outCmd = _newCommand;
        _hasNewCommand = false;
        got = true;
    }
    xSemaphoreGive(_mutex);
    return got;
}

void CommunicationManager::queueCommandAck(const char* commandId, const char* status) {
    if (!_mutex || xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) != pdTRUE) return;
    snprintf(_ackCmdId, sizeof(_ackCmdId), "%s", commandId);
    snprintf(_ackStatus, sizeof(_ackStatus), "%s", status);
    _hasPendingAck = true;
    xSemaphoreGive(_mutex);
}

CloudStatus CommunicationManager::getStatus() const {
    return {_wifiConnected, _wifiRssi, _firebaseAuthed, _lastTelemetryOk, _lastSyncMs};
}

void CommunicationManager::networkTaskEntry(void* arg) {
    static_cast<CommunicationManager*>(arg)->runNetworkLoop();
}

void CommunicationManager::runNetworkLoop() {
    uint32_t lastTelemetryMs = 0;
    uint32_t lastConfigMs = 0;
    uint32_t lastCmdMs = 0;
    uint32_t telemetryIntervalMs = Config::TELEMETRY_INTERVAL_MS;

    for (;;) {
        _wifi.update();
        _wifiConnected = _wifi.isConnected();
        _wifiRssi = _wifi.getRssi();

        if (_wifiConnected && _firebase.isConfigured()) {
            const uint32_t now = millis();

            // 1. Ack any executed remote command
            char ackId[36]{};
            char ackSt[16]{};
            bool doAck = false;
            if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                if (_hasPendingAck) {
                    snprintf(ackId, sizeof(ackId), "%s", _ackCmdId);
                    snprintf(ackSt, sizeof(ackSt), "%s", _ackStatus);
                    _hasPendingAck = false;
                    doAck = true;
                }
                xSemaphoreGive(_mutex);
            }
            if (doAck) _firebase.ackCommand(ackId, ackSt);

            // 2. Upload pending NVS event (highest priority)
            StoredEvent ev{};
            bool doUpload = false;
            if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                if (_hasPendingUpload) {
                    ev = _pendingUpload;
                    doUpload = true;
                }
                xSemaphoreGive(_mutex);
            }
            if (doUpload && _firebase.uploadEvent(ev)) {
                if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                    snprintf(_syncedEventId, sizeof(_syncedEventId), "%s", ev.event.eventId);
                    _hasSyncedEvent = true;
                    _hasPendingUpload = false;
                    xSemaphoreGive(_mutex);
                }
                _lastSyncMs = now;
            }

            // 3. Push live RTDB telemetry
            if (now - lastTelemetryMs >= telemetryIntervalMs) {
                lastTelemetryMs = now;
                TelemetrySnapshot t{};
                bool hasT = false;
                if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                    if (_hasTelemetry) {
                        t = _latestTelemetry;
                        hasT = true;
                    }
                    xSemaphoreGive(_mutex);
                }
                if (hasT) {
                    _lastTelemetryOk = _firebase.pushTelemetry(t);
                    if (_lastTelemetryOk) {
                        _lastSyncMs = now;
                    }
                }
            }

            // 4. Sync remote configuration
            if (now - lastConfigMs >= Config::CONFIG_SYNC_INTERVAL_MS) {
                lastConfigMs = now;
                RemoteConfig cfg{};
                if (_firebase.fetchConfig(cfg) && cfg.valid) {
                    if (cfg.telemetryIntervalMs >= 1000 && cfg.telemetryIntervalMs <= 60000) {
                        telemetryIntervalMs = cfg.telemetryIntervalMs;
                    }
                    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                        _newConfig = cfg;
                        _hasNewConfig = true;
                        xSemaphoreGive(_mutex);
                    }
                }
            }

            // 5. Poll remote commands
            if (now - lastCmdMs >= Config::COMMAND_POLL_INTERVAL_MS) {
                lastCmdMs = now;
                RemoteCommand cmd{};
                if (_firebase.pollPendingCommand(cmd) && cmd.valid) {
                    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                        if (!_hasNewCommand) {
                            _newCommand = cmd;
                            _hasNewCommand = true;
                        }
                        xSemaphoreGive(_mutex);
                    }
                }
            }

            _firebaseAuthed = _firebase.isAuthenticated();
        } else {
            _firebaseAuthed = false;
            _lastTelemetryOk = false;
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
