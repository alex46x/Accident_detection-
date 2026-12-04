#include "call_service.h"

#include <cstdio>

#include "config.h"

void CallService::begin(GsmManager* gsm) {
    _gsm = gsm;
    _state = DeliveryState::IDLE;
}

void CallService::queueEmergencyCall(const char* phone) {
    if (!phone || phone[0] == '\0') return;
    snprintf(_phone, sizeof(_phone), "%s", phone);
    _attempts = 0;
    _nextTryMs = 0;
    _state = DeliveryState::PENDING;
}

void CallService::update() {
    if (!_gsm) return;

    if (_state == DeliveryState::IN_PROGRESS) {
        const GsmOpResult res = _gsm->getLastCallResult();
        if (res == GsmOpResult::SUCCEEDED) {
            _state = DeliveryState::SENT;
            Serial.println("[CALL] Emergency call completed");
        } else if (res == GsmOpResult::FAILED) {
            if (_attempts <= Config::GSM_MAX_RETRIES) {
                _state = DeliveryState::PENDING;
                _nextTryMs = millis() + 2000;
                Serial.printf("[CALL] Call failed, retrying (%u/%u)...\n",
                              _attempts, Config::GSM_MAX_RETRIES);
            } else {
                _state = DeliveryState::FAILED;
                Serial.println("[CALL] Failed after max retries");
            }
        }
        return;
    }

    if (_state == DeliveryState::PENDING && millis() >= _nextTryMs) {
        if (_gsm->startCall(_phone)) {
            _attempts++;
            _state = DeliveryState::IN_PROGRESS;
        }
    }
}
