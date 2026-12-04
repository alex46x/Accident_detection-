#pragma once

#include <Arduino.h>

struct GpsData {
    double latitude;
    double longitude;
    double speedKmh;
    uint32_t satellites;
    uint32_t fixAgeMs;
    uint32_t charsProcessed;
    bool hasFix;
    bool isRecent;
};

class GpsDriver {
public:
    void begin(int rxPin, int txPin, uint32_t baud = 9600);
    void update();
    GpsData getData() const;

private:
    bool _begun = false;
};
