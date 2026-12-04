#include "gps_driver.h"

#include <HardwareSerial.h>
#include <TinyGPSPlus.h>

namespace {
HardwareSerial gpsSerial(1);
TinyGPSPlus gps;
constexpr uint32_t MAX_FIX_AGE_MS = 5000;
}  // namespace

void GpsDriver::begin(int rxPin, int txPin, uint32_t baud) {
    gpsSerial.begin(baud, SERIAL_8N1, rxPin, txPin);
    _begun = true;
}

void GpsDriver::update() {
    if (!_begun) return;
    while (gpsSerial.available() > 0) {
        gps.encode(gpsSerial.read());
    }
}

GpsData GpsDriver::getData() const {
    GpsData data{};
    data.charsProcessed = gps.charsProcessed();
    data.satellites = gps.satellites.isValid() ? gps.satellites.value() : 0;
    data.hasFix = gps.location.isValid();
    data.fixAgeMs = data.hasFix ? gps.location.age() : UINT32_MAX;
    data.isRecent = data.hasFix && (data.fixAgeMs <= MAX_FIX_AGE_MS);
    data.latitude = data.hasFix ? gps.location.lat() : 0.0;
    data.longitude = data.hasFix ? gps.location.lng() : 0.0;
    data.speedKmh = gps.speed.isValid() ? gps.speed.kmph() : 0.0;
    return data;
}
