#pragma once

#include <Arduino.h>

#include "drivers/gsm_manager.h"
#include "system_state.h"

enum class DeliveryState {
    IDLE,
    PENDING,
    IN_PROGRESS,
    SENT,
    FAILED
};

class SmsService {
public:
    void begin(GsmManager* gsm);
    void queueEmergencySms(const char* phone, const AccidentEvent& ev);
    void update();

    DeliveryState getState() const { return _state; }
    static const char* stateToString(DeliveryState s);

private:
    GsmManager* _gsm = nullptr;
    DeliveryState _state = DeliveryState::IDLE;
    char _phone[24]{};
    char _body[180]{};
    uint8_t _attempts = 0;
    uint32_t _nextTryMs = 0;
};
