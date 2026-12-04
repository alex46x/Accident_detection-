#include "wifi_service.h"

#include <WiFi.h>
#include <cstring>

#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.h.example"
#endif

void WifiService::begin() {
    _configured = (strcmp(Secrets::WIFI_SSID, "YOUR_WIFI_SSID") != 0 &&
                   Secrets::WIFI_SSID[0] != '\0');
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    if (!_configured) {
        Serial.println("[WIFI] Placeholder SSID in secrets; Wi-Fi disabled until configured");
        return;
    }

    WiFi.begin(Secrets::WIFI_SSID, Secrets::WIFI_PASSWORD);
    _lastConnectAttemptMs = millis();
    Serial.printf("[WIFI] Connecting to %s...\n", Secrets::WIFI_SSID);
}

void WifiService::update() {
    if (!_configured || WiFi.status() == WL_CONNECTED) return;

    const uint32_t now = millis();
    if (now - _lastConnectAttemptMs >= Config::WIFI_RECONNECT_INTERVAL_MS) {
        _lastConnectAttemptMs = now;
        WiFi.disconnect();
        WiFi.begin(Secrets::WIFI_SSID, Secrets::WIFI_PASSWORD);
    }
}

bool WifiService::isConnected() const {
    return _configured && (WiFi.status() == WL_CONNECTED);
}

int WifiService::getRssi() const {
    return isConnected() ? WiFi.RSSI() : 0;
}
