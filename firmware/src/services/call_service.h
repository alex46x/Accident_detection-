#pragma once

#include <Arduino.h>

#include "drivers/gsm_manager.h"
#include "services/sms_service.h"

class CallService {
public:
    void begin(GsmManager* gsm);
    void queueEmergencyCall(const char* phone);
    void update();

    DeliveryState getState() const { return _state; }

private:
    GsmManager* _gsm = nullptr;
    DeliveryState _state = DeliveryState::IDLE;
    char _phone[24]{};
    uint8_t _attempts = 0;
    uint32_t _nextTryMs = 0;
};
