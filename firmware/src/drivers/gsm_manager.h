#pragma once

#include <Arduino.h>

enum class GsmOpResult {
    NONE,
    IN_PROGRESS,
    SUCCEEDED,
    FAILED
};

struct GsmStatus {
    bool modemResponding;
    bool simReady;
    bool networkRegistered;
    uint8_t csq;       // 0..31 (99 = unknown)
    int rssiDbm;       // Approximate dBm (-113 to -51, 0 if unknown)
    bool busy;
};

class GsmManager {
public:
    void begin(int rxPin, int txPin, uint32_t baud = 9600);
    void update();

    bool startSms(const char* phone, const char* body);
    bool startCall(const char* phone);

    GsmStatus getStatus() const;
    GsmOpResult getLastSmsResult() const { return _lastSmsResult; }
    GsmOpResult getLastCallResult() const { return _lastCallResult; }

private:
    enum class State {
        INIT_AT,
        INIT_ECHO_OFF,
        INIT_SMS_TEXT,
        CHECK_SIM,
        CHECK_CREG,
        CHECK_CSQ,
        IDLE,
        SMS_WAIT_PROMPT,
        SMS_WAIT_CONFIRM,
        CALL_WAIT_OK,
        CALL_ACTIVE,
        CALL_HANGUP
    };

    State _state = State::INIT_AT;
    uint32_t _stateStartMs = 0;
    uint32_t _lastPollMs = 0;
    bool _begun = false;

    bool _modemOk = false;
    bool _simReady = false;
    bool _registered = false;
    uint8_t _csq = 99;
    int _rssiDbm = 0;

    GsmOpResult _lastSmsResult = GsmOpResult::NONE;
    GsmOpResult _lastCallResult = GsmOpResult::NONE;

    char _rxBuf[192]{};
    size_t _rxLen = 0;

    char _pendingPhone[24]{};
    char _pendingBody[180]{};

    void sendCmd(const char* cmd, State nextState);
    void transition(State next);
    void readSerialLines();
    void handleLine(const char* line);
};
