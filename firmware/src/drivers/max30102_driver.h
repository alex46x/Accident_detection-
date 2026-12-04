#pragma once

#include <Arduino.h>

struct HeartRateData {
    uint32_t irValue;
    float bpm;          // Smoothed BPM
    bool initialized;
    bool fingerDetected;
    bool signalValid;   // True only when finger is present and recent beat is in range
    uint8_t historyCount;
    float history[16];  // Fixed ring buffer of recent valid BPM readings
};

class Max30102Driver {
public:
    bool begin();
    void update();
    HeartRateData getData() const;

private:
    static constexpr uint8_t AVG_SIZE = 4;
    static constexpr uint8_t HISTORY_SIZE = 16;
    static constexpr uint32_t BEAT_TIMEOUT_MS = 4000;

    bool _initialized = false;
    uint32_t _lastIr = 0;
    bool _fingerDetected = false;
    bool _signalValid = false;

    uint32_t _lastBeatMs = 0;
    float _rates[AVG_SIZE]{};
    uint8_t _rateIdx = 0;
    uint8_t _rateCount = 0;
    float _bpmAvg = 0.0f;

    float _history[HISTORY_SIZE]{};
    uint8_t _histHead = 0;
    uint8_t _histCount = 0;

    void resetBeatState();
    void pushHistory(float bpm);
};
