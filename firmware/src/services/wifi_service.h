#pragma once

#include <Arduino.h>

class WifiService {
public:
    void begin();
    void update();
    bool isConnected() const;
    int getRssi() const;
    bool isConfigured() const { return _configured; }

private:
    bool _configured = false;
    uint32_t _lastConnectAttemptMs = 0;
};
