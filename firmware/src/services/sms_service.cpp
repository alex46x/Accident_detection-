#include "sms_service.h"

#include <cstdio>

#include "config.h"
#include "state_manager.h"

void SmsService::begin(GsmManager* gsm) {
    _gsm = gsm;
    _state = DeliveryState::IDLE;
}

void SmsService::queueEmergencySms(const char* phone, const AccidentEvent& ev) {
    if (!phone || phone[0] == '\0') return;
    snprintf(_phone, sizeof(_phone), "%s", phone);

    if (ev.gpsValid) {
        snprintf(_body, sizeof(_body),
                 "SENTINEL %s %s (%s) %.1fG %.0fkm/h https://maps.google.com/?q=%.5f,%.5f",
                 ev.deviceId,
                 ev.eventId,
                 StateManager::reasonToString(ev.reason),
                 ev.impactG,
                 ev.speedKmh,
                 ev.latitude,
                 ev.longitude);
    } else {
        snprintf(_body, sizeof(_body),
                 "SENTINEL %s %s (%s) %.1fG GPS:UNAVAILABLE",
                 ev.deviceId,
                 ev.eventId,
                 StateManager::reasonToString(ev.reason),
                 ev.impactG);
    }

    _attempts = 0;
    _nextTryMs = 0;
    _state = DeliveryState::PENDING;
}

void SmsService::update() {
    if (!_gsm) return;

    if (_state == DeliveryState::IN_PROGRESS) {
        const GsmOpResult res = _gsm->getLastSmsResult();
        if (res == GsmOpResult::SUCCEEDED) {
            _state = DeliveryState::SENT;
            Serial.println("[SMS] Emergency SMS sent");
        } else if (res == GsmOpResult::FAILED) {
            if (_attempts <= Config::GSM_MAX_RETRIES) {
                _state = DeliveryState::PENDING;
                _nextTryMs = millis() + 2000;
                Serial.printf("[SMS] Send failed, retrying (%u/%u)...\n",
                              _attempts, Config::GSM_MAX_RETRIES);
            } else {
                _state = DeliveryState::FAILED;
                Serial.println("[SMS] Failed after max retries");
            }
        }
        return;
    }

    if (_state == DeliveryState::PENDING && millis() >= _nextTryMs) {
        if (_gsm->startSms(_phone, _body)) {
            _attempts++;
            _state = DeliveryState::IN_PROGRESS;
        }
    }
}

const char* SmsService::stateToString(DeliveryState s) {
    switch (s) {
        case DeliveryState::IDLE: return "IDLE";
        case DeliveryState::PENDING: return "PENDING";
        case DeliveryState::IN_PROGRESS: return "IN_PROGRESS";
        case DeliveryState::SENT: return "SENT";
        case DeliveryState::FAILED: return "FAILED";
        default: return "UNKNOWN";
    }
}
