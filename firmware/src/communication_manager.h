#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "services/firebase_service.h"
#include "services/local_storage.h"
#include "services/wifi_service.h"

struct CloudStatus {
    bool wifiConnected;
    int wifiRssi;
    bool firebaseAuthed;
    bool lastTelemetryOk;
    uint32_t lastSyncMs;
};

class CommunicationManager {
public:
    void begin();

    // Called from Core 1 (non-blocking)
    void publishTelemetry(const TelemetrySnapshot& t);
    void submitPendingEvent(const StoredEvent& ev);
    bool popSyncedEventId(char* outId, size_t len);
    bool popRemoteConfig(RemoteConfig& outCfg);
    bool popRemoteCommand(RemoteCommand& outCmd);
    void queueCommandAck(const char* commandId, const char* status);
    CloudStatus getStatus() const;

private:
    WifiService _wifi;
    FirebaseService _firebase;
    SemaphoreHandle_t _mutex = nullptr;

    TelemetrySnapshot _latestTelemetry{};
    bool _hasTelemetry = false;

    StoredEvent _pendingUpload{};
    bool _hasPendingUpload = false;

    char _syncedEventId[32]{};
    bool _hasSyncedEvent = false;

    RemoteConfig _newConfig{};
    bool _hasNewConfig = false;

    RemoteCommand _newCommand{};
    bool _hasNewCommand = false;

    char _ackCmdId[36]{};
    char _ackStatus[16]{};
    bool _hasPendingAck = false;

    bool _wifiConnected = false;
    int _wifiRssi = 0;
    bool _firebaseAuthed = false;
    bool _lastTelemetryOk = false;
    uint32_t _lastSyncMs = 0;

    static void networkTaskEntry(void* arg);
    void runNetworkLoop();
};
