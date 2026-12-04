#pragma once

#include <Arduino.h>

enum class Mq3State {
    WARMING_UP,
    CALIBRATING,
    READY,
    FAULT
};

struct Mq3Data {
    Mq3State state;
    uint16_t rawAdc;
    int millivolts;
    int baselineMv;
    int deltaMv;
    bool warningActive;
};

class Mq3Driver {
public:
    void begin(int adcPin, int warnDeltaMv = 350);
    void update();
    void recalibrate();
    void setWarnDeltaMv(int warnDeltaMv) { _warnDeltaMv = warnDeltaMv; }
    Mq3Data getData() const;

    static const char* stateToString(Mq3State state);

private:
    int _pin = -1;
    int _warnDeltaMv = 350;
    Mq3State _state = Mq3State::WARMING_UP;

    uint32_t _startMs = 0;
    uint32_t _calStartMs = 0;
    uint32_t _lastSampleMs = 0;

    uint16_t _rawAdc = 0;
    int _mv = 0;
    int _baselineMv = 0;
    int64_t _calSumMv = 0;
    uint32_t _calSamples = 0;
    bool _warningActive = false;
};
