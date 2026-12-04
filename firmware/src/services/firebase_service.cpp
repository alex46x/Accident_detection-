#include "firebase_service.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <cstring>

#include "config.h"
#include "state_manager.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.h.example"
#endif

namespace {
String postJson(const String& url, const String& payload, const String& bearer, int& httpCodeOut) {
    WiFiClientSecure client;
    // ponytail: skips root CA bundle maintenance; pin Google Trust Services CA for production
    client.setInsecure();

    HTTPClient http;
    http.setTimeout(8000);
    if (!http.begin(client, url)) {
        httpCodeOut = -1;
        return "";
    }
    http.addHeader("Content-Type", "application/json");
    if (bearer.length() > 0) {
        http.addHeader("Authorization", "Bearer " + bearer);
    }

    httpCodeOut = http.POST(payload);
    String resp = (httpCodeOut > 0) ? http.getString() : "";
    http.end();
    return resp;
}

String requestJson(const char* method, const String& url, const String& payload, int& httpCodeOut) {
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setTimeout(8000);
    if (!http.begin(client, url)) {
        httpCodeOut = -1;
        return "";
    }
    if (payload.length() > 0) {
        http.addHeader("Content-Type", "application/json");
    }

    httpCodeOut = http.sendRequest(method, payload);
    String resp = (httpCodeOut > 0) ? http.getString() : "";
    http.end();
    return resp;
}
}  // namespace

bool FirebaseService::isConfigured() const {
    return (strcmp(Secrets::FIREBASE_API_KEY, "YOUR_FIREBASE_WEB_API_KEY") != 0 &&
            Secrets::FIREBASE_API_KEY[0] != '\0');
}

bool FirebaseService::ensureAuthenticated() {
    if (!isConfigured()) return false;
    if (_idToken.length() == 0) {
        return signIn();
    }
    if (millis() - _tokenObtainedMs >= Config::TOKEN_REFRESH_INTERVAL_MS) {
        return refreshIdToken() || signIn();
    }
    return true;
}

bool FirebaseService::signIn() {
    JsonDocument doc;
    doc["email"] = Secrets::FIREBASE_DEVICE_EMAIL;
    doc["password"] = Secrets::FIREBASE_DEVICE_PASSWORD;
    doc["returnSecureToken"] = true;

    String body;
    serializeJson(doc, body);

    const String url = String("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=") +
                       Secrets::FIREBASE_API_KEY;
    int code = 0;
    const String resp = postJson(url, body, "", code);
    if (code != 200) {
        Serial.printf("[FB] Auth failed (HTTP %d)\n", code);
        return false;
    }

    JsonDocument out;
    if (deserializeJson(out, resp) != DeserializationError::Ok) return false;
    _idToken = out["idToken"].as<String>();
    _refreshToken = out["refreshToken"].as<String>();
    _tokenObtainedMs = millis();
    Serial.println("[FB] Authenticated OK");
    return _idToken.length() > 0;
}

bool FirebaseService::refreshIdToken() {
    if (_refreshToken.length() == 0) return false;
    const String url = String("https://securetoken.googleapis.com/v1/token?key=") +
                       Secrets::FIREBASE_API_KEY;
    const String body = String("{\"grant_type\":\"refresh_token\",\"refresh_token\":\"") +
                        _refreshToken + "\"}";
    int code = 0;
    const String resp = postJson(url, body, "", code);
    if (code != 200) return false;

    JsonDocument out;
    if (deserializeJson(out, resp) != DeserializationError::Ok) return false;
    _idToken = out["id_token"].as<String>();
    _refreshToken = out["refresh_token"].as<String>();
    _tokenObtainedMs = millis();
    return _idToken.length() > 0;
}

bool FirebaseService::pushTelemetry(const TelemetrySnapshot& t) {
    if (!ensureAuthenticated()) return false;

    JsonDocument doc;
    doc["status"] = "ONLINE";
    doc["state"] = StateManager::stateToString(t.state);
    doc["firmwareVersion"] = Config::FIRMWARE_VERSION;
    doc["uptimeSec"] = t.uptimeSec;

    JsonObject gps = doc["gps"].to<JsonObject>();
    gps["valid"] = t.gpsValid;
    gps["latitude"] = t.latitude;
    gps["longitude"] = t.longitude;
    gps["speedKmh"] = t.speedKmh;
    gps["satellites"] = t.satellites;

    JsonObject sensors = doc["sensors"].to<JsonObject>();
    sensors["accelX"] = t.accelX;
    sensors["accelY"] = t.accelY;
    sensors["accelZ"] = t.accelZ;
    sensors["gyroX"] = t.gyroX;
    sensors["gyroY"] = t.gyroY;
    sensors["gyroZ"] = t.gyroZ;
    sensors["heartRateBpm"] = t.heartRateValid ? t.heartRateBpm : 0.0f;
    sensors["heartRateValid"] = t.heartRateValid;
    sensors["mq3Mv"] = t.mq3Mv;
    sensors["mq3Warning"] = t.mq3Warning;

    JsonObject bat = doc["battery"].to<JsonObject>();
    bat["voltage"] = t.batteryV;
    bat["percent"] = t.batteryPct;
    bat["powerLoss"] = t.powerLoss;

    JsonObject conn = doc["connectivity"].to<JsonObject>();
    conn["wifiRssi"] = t.wifiRssi;
    conn["gsmRegistered"] = t.gsmRegistered;
    conn["gsmCsq"] = t.gsmCsq;

    JsonObject ts = doc["lastSeen"].to<JsonObject>();
    ts[".sv"] = "timestamp";

    String body;
    serializeJson(doc, body);

    const String url = String(Secrets::FIREBASE_RTDB_URL) + "/devices/" +
                       Config::DEVICE_ID + ".json?auth=" + _idToken;
    int code = 0;
    requestJson("PATCH", url, body, code);
    if (code == 401) _idToken = "";
    if (code < 200 || code >= 300) {
        Serial.printf("[FB] RTDB PATCH failed (HTTP %d)\n", code);
        return false;
    }
    return true;
}

bool FirebaseService::uploadEvent(const StoredEvent& stored) {
    if (!ensureAuthenticated()) return false;
    const AccidentEvent& ev = stored.event;

    JsonDocument doc;
    JsonObject f = doc["fields"].to<JsonObject>();
    f["deviceId"]["stringValue"] = ev.deviceId;
    f["eventId"]["stringValue"] = ev.eventId;
    f["eventType"]["stringValue"] = StateManager::stateToString(ev.state);
    f["reason"]["stringValue"] = StateManager::reasonToString(ev.reason);
    f["timestampMs"]["integerValue"] = String(ev.timestampMs);
    f["latitude"]["doubleValue"] = ev.latitude;
    f["longitude"]["doubleValue"] = ev.longitude;
    f["gpsValid"]["booleanValue"] = ev.gpsValid;
    f["speed"]["doubleValue"] = ev.speedKmh;
    f["impact"]["doubleValue"] = ev.impactG;
    f["tiltDeg"]["doubleValue"] = ev.tiltDeg;
    f["heartRateBpm"]["doubleValue"] = ev.heartRateBpm;
    f["mq3Warning"]["booleanValue"] = ev.mq3Warning;
    f["notificationStatus"]["stringValue"] = stored.gsmDispatched ? "GSM_SENT" : "PENDING";
    f["verificationStatus"]["stringValue"] =
        (ev.state == SystemState::CANCELLED) ? "FALSE_ALARM" : "UNVERIFIED";

    String body;
    serializeJson(doc, body);

    const String url = String("https://firestore.googleapis.com/v1/projects/") +
                       Secrets::FIREBASE_PROJECT_ID +
                       "/databases/(default)/documents/accidents?documentId=" +
                       ev.eventId;
    int code = 0;
    postJson(url, body, _idToken, code);
    if (code == 401) _idToken = "";
    // 200/201 created, 409 already exists (idempotent)
    return (code == 200 || code == 201 || code == 409);
}

bool FirebaseService::fetchConfig(RemoteConfig& out) {
    out.valid = false;
    if (!ensureAuthenticated()) return false;

    const String url = String(Secrets::FIREBASE_RTDB_URL) + "/configurations/" +
                       Config::DEVICE_ID + ".json?auth=" + _idToken;
    int code = 0;
    const String resp = requestJson("GET", url, "", code);
    if (code != 200 || resp == "null" || resp.length() == 0) return false;

    JsonDocument doc;
    if (deserializeJson(doc, resp) != DeserializationError::Ok) return false;

    out.valid = true;
    out.detectionEnabled = doc["detectionEnabled"] | true;
    out.maintenanceMode = doc["maintenanceMode"] | false;
    out.buzzerEnabled = doc["buzzerEnabled"] | true;
    out.smsEnabled = doc["smsEnabled"] | true;
    out.callEnabled = doc["callEnabled"] | true;
    out.confirmationDurationMs = doc["confirmationDuration"] | 15000U;
    out.impactThresholdG = doc["impactThreshold"] | 4.0f;
    out.telemetryIntervalMs = doc["telemetryInterval"] | Config::TELEMETRY_INTERVAL_MS;
    out.version = doc["version"] | 1U;
    snprintf(out.emergencyContact, sizeof(out.emergencyContact), "%s",
             doc["emergencyContact"] | Config::EMERGENCY_CONTACT_PRIMARY);
    return true;
}

bool FirebaseService::pollPendingCommand(RemoteCommand& out) {
    out.valid = false;
    if (!ensureAuthenticated()) return false;

    const String url = String(Secrets::FIREBASE_RTDB_URL) + "/commands/" +
                       Config::DEVICE_ID + ".json?auth=" + _idToken;
    int code = 0;
    const String resp = requestJson("GET", url, "", code);
    if (code != 200 || resp == "null" || resp.length() == 0) return false;

    JsonDocument doc;
    if (deserializeJson(doc, resp) != DeserializationError::Ok) return false;

    for (JsonPair kv : doc.as<JsonObject>()) {
        JsonObject cmd = kv.value().as<JsonObject>();
        const char* status = cmd["status"] | "";
        if (strcmp(status, "PENDING") == 0) {
            out.valid = true;
            snprintf(out.commandId, sizeof(out.commandId), "%s", kv.key().c_str());
            snprintf(out.type, sizeof(out.type), "%s", cmd["type"] | "");
            out.expiresAtMs = cmd["expiresAt"] | 0ULL;
            return true;
        }
    }
    return false;
}

bool FirebaseService::ackCommand(const char* commandId, const char* status) {
    if (!ensureAuthenticated() || !commandId) return false;

    JsonDocument doc;
    doc["status"] = status;
    JsonObject ts = doc["ackAt"].to<JsonObject>();
    ts[".sv"] = "timestamp";

    String body;
    serializeJson(doc, body);

    const String url = String(Secrets::FIREBASE_RTDB_URL) + "/commands/" +
                       Config::DEVICE_ID + "/" + commandId + ".json?auth=" + _idToken;
    int code = 0;
    requestJson("PATCH", url, body, code);
    return (code >= 200 && code < 300);
}
