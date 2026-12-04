#pragma once

#include <Arduino.h>

#include "services/local_storage.h"
#include "system_state.h"

struct TelemetrySnapshot {
    SystemState state;
    double latitude;
    double longitude;
    double speedKmh;
    bool gpsValid;
    uint32_t satellites;
    float accelX;
    float accelY;
    float accelZ;
    float gyroX;
    float gyroY;
    float gyroZ;
    float heartRateBpm;
    bool heartRateValid;
    int mq3Mv;
    bool mq3Warning;
    float batteryV;
    uint8_t batteryPct;
    bool powerLoss;
    int wifiRssi;
    bool gsmRegistered;
    uint8_t gsmCsq;
    uint32_t uptimeSec;
};

struct RemoteConfig {
    bool valid;
    bool detectionEnabled;
    bool maintenanceMode;
    bool buzzerEnabled;
    bool smsEnabled;
    bool callEnabled;
    uint32_t confirmationDurationMs;
    float impactThresholdG;
    uint32_t telemetryIntervalMs;
    uint32_t version;
    char emergencyContact[24];
};

struct RemoteCommand {
    bool valid;
    char commandId[36];
    char type[32];
    uint64_t expiresAtMs;
};

class FirebaseService {
public:
    bool isConfigured() const;
    bool isAuthenticated() const { return _idToken.length() > 0; }

    bool ensureAuthenticated();
    bool pushTelemetry(const TelemetrySnapshot& t);
    bool uploadEvent(const StoredEvent& ev);
    bool fetchConfig(RemoteConfig& out);
    bool pollPendingCommand(RemoteCommand& out);
    bool ackCommand(const char* commandId, const char* status);

private:
    String _idToken;
    String _refreshToken;
    uint32_t _tokenObtainedMs = 0;

    bool signIn();
    bool refreshIdToken();
};
