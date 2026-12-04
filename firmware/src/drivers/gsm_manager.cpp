#include "gsm_manager.h"

#include <HardwareSerial.h>
#include <cstring>

#include "config.h"

namespace {
HardwareSerial gsmSerial(2);
}

void GsmManager::begin(int rxPin, int txPin, uint32_t baud) {
    gsmSerial.begin(baud, SERIAL_8N1, rxPin, txPin);
    _begun = true;
    _rxLen = 0;
    _lastPollMs = 0;
    sendCmd("AT", State::INIT_AT);
}

void GsmManager::update() {
    if (!_begun) return;

    readSerialLines();
    const uint32_t now = millis();

    // Handle active timeouts
    switch (_state) {
        case State::IDLE:
            if (now - _lastPollMs >= Config::GSM_POLL_INTERVAL_MS) {
                _lastPollMs = now;
                sendCmd(_modemOk ? "AT+CREG?" : "AT", _modemOk ? State::CHECK_CREG : State::INIT_AT);
            }
            break;

        case State::SMS_WAIT_PROMPT:
            // Detect '>' prompt even without trailing newline
            if (_rxLen > 0 && strchr(_rxBuf, '>') != nullptr) {
                _rxLen = 0;
                _rxBuf[0] = '\0';
                gsmSerial.print(_pendingBody);
                gsmSerial.write(26);  // Ctrl+Z
                transition(State::SMS_WAIT_CONFIRM);
            } else if (now - _stateStartMs >= Config::GSM_AT_TIMEOUT_MS) {
                _lastSmsResult = GsmOpResult::FAILED;
                transition(State::IDLE);
            }
            break;

        case State::SMS_WAIT_CONFIRM:
            if (now - _stateStartMs >= Config::GSM_SMS_TIMEOUT_MS) {
                _lastSmsResult = GsmOpResult::FAILED;
                transition(State::IDLE);
            }
            break;

        case State::CALL_ACTIVE:
            if (now - _stateStartMs >= Config::GSM_CALL_DURATION_MS) {
                sendCmd("ATH", State::CALL_HANGUP);
            }
            break;

        default:
            if (now - _stateStartMs >= Config::GSM_AT_TIMEOUT_MS) {
                if (_state == State::INIT_AT) {
                    _modemOk = false;
                    _simReady = false;
                    _registered = false;
                } else if (_state == State::CALL_WAIT_OK || _state == State::CALL_HANGUP) {
                    _lastCallResult = GsmOpResult::FAILED;
                }
                transition(State::IDLE);
            }
            break;
    }
}

bool GsmManager::startSms(const char* phone, const char* body) {
    if (!_begun || _state != State::IDLE || !phone || !body) return false;
    snprintf(_pendingPhone, sizeof(_pendingPhone), "%s", phone);
    snprintf(_pendingBody, sizeof(_pendingBody), "%s", body);
    _lastSmsResult = GsmOpResult::IN_PROGRESS;

    char cmd[40];
    snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"", _pendingPhone);
    sendCmd(cmd, State::SMS_WAIT_PROMPT);
    return true;
}

bool GsmManager::startCall(const char* phone) {
    if (!_begun || _state != State::IDLE || !phone) return false;
    snprintf(_pendingPhone, sizeof(_pendingPhone), "%s", phone);
    _lastCallResult = GsmOpResult::IN_PROGRESS;

    char cmd[36];
    snprintf(cmd, sizeof(cmd), "ATD%s;", _pendingPhone);
    sendCmd(cmd, State::CALL_WAIT_OK);
    return true;
}

GsmStatus GsmManager::getStatus() const {
    return {
        _modemOk,
        _simReady,
        _registered,
        _csq,
        _rssiDbm,
        _state != State::IDLE
    };
}

void GsmManager::sendCmd(const char* cmd, State nextState) {
    _rxLen = 0;
    _rxBuf[0] = '\0';
    gsmSerial.print(cmd);
    gsmSerial.print("\r\n");
    transition(nextState);
}

void GsmManager::transition(State next) {
    _state = next;
    _stateStartMs = millis();
}

void GsmManager::readSerialLines() {
    while (gsmSerial.available() > 0) {
        const char c = static_cast<char>(gsmSerial.read());
        if (c == '\r') continue;
        if (c == '\n') {
            if (_rxLen > 0) {
                _rxBuf[_rxLen] = '\0';
                handleLine(_rxBuf);
                _rxLen = 0;
                _rxBuf[0] = '\0';
            }
        } else if (_rxLen < sizeof(_rxBuf) - 1) {
            _rxBuf[_rxLen++] = c;
            _rxBuf[_rxLen] = '\0';
        }
    }
}

void GsmManager::handleLine(const char* line) {
    if (strstr(line, "+CPIN: READY") != nullptr) {
        _simReady = true;
    } else if (strstr(line, "+CREG:") != nullptr) {
        int n = 0, stat = 0;
        if (sscanf(line, "+CREG: %d,%d", &n, &stat) == 2 || sscanf(line, "+CREG: %d", &stat) == 1) {
            _registered = (stat == 1 || stat == 5);
        }
    } else if (strstr(line, "+CSQ:") != nullptr) {
        int rssi = 99, ber = 0;
        if (sscanf(line, "+CSQ: %d,%d", &rssi, &ber) >= 1) {
            _csq = static_cast<uint8_t>(rssi);
            _rssiDbm = (rssi >= 0 && rssi <= 31) ? (-113 + 2 * rssi) : 0;
        }
    }

    const bool isOk = (strcmp(line, "OK") == 0);
    const bool isErr = (strstr(line, "ERROR") != nullptr);

    switch (_state) {
        case State::INIT_AT:
            if (isOk) {
                _modemOk = true;
                sendCmd("ATE0", State::INIT_ECHO_OFF);
            }
            break;
        case State::INIT_ECHO_OFF:
            if (isOk) sendCmd("AT+CMGF=1", State::INIT_SMS_TEXT);
            break;
        case State::INIT_SMS_TEXT:
            if (isOk) sendCmd("AT+CPIN?", State::CHECK_SIM);
            break;
        case State::CHECK_SIM:
            if (isOk || isErr) sendCmd("AT+CREG?", State::CHECK_CREG);
            break;
        case State::CHECK_CREG:
            if (isOk || isErr) sendCmd("AT+CSQ", State::CHECK_CSQ);
            break;
        case State::CHECK_CSQ:
            if (isOk || isErr) transition(State::IDLE);
            break;
        case State::SMS_WAIT_CONFIRM:
            if (isOk) {
                _lastSmsResult = GsmOpResult::SUCCEEDED;
                transition(State::IDLE);
            } else if (isErr) {
                _lastSmsResult = GsmOpResult::FAILED;
                transition(State::IDLE);
            }
            break;
        case State::CALL_WAIT_OK:
            if (isOk) {
                transition(State::CALL_ACTIVE);
            } else if (isErr) {
                _lastCallResult = GsmOpResult::FAILED;
                transition(State::IDLE);
            }
            break;
        case State::CALL_ACTIVE:
            if (strstr(line, "NO CARRIER") != nullptr ||
                strstr(line, "BUSY") != nullptr ||
                strstr(line, "NO ANSWER") != nullptr) {
                _lastCallResult = GsmOpResult::SUCCEEDED;
                transition(State::IDLE);
            }
            break;
        case State::CALL_HANGUP:
            if (isOk || isErr) {
                _lastCallResult = GsmOpResult::SUCCEEDED;
                transition(State::IDLE);
            }
            break;
        default:
            break;
    }
}
