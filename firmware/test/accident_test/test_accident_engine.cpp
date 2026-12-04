#include <cassert>
#include <cstdio>

#include "accident_engine.h"
#include "state_manager.h"

namespace {
EngineImuInput calmImu() {
    return {0.0f, 0.0f, 9.80665f, 0.0f, 0.0f, 0.0f, true};
}

StateSensorContext sampleCtx(bool gpsValid = true, double speed = 45.0) {
    return {23.8103, 90.4125, gpsValid, speed, 76.0f, true, false};
}
}  // namespace

int main() {
    // 1. Pothole & normal braking rejection
    {
        AccidentEngine eng;
        EngineGpsInput gps{40.0, true};
        uint32_t t = 0;
        for (int i = 0; i < 10; i++, t += 20) {
            assert(!eng.update(calmImu(), gps, t).triggered);
        }
        // Single-sample 4.3G pothole with low gyro -> rejected
        EngineImuInput pothole{0.0f, 0.0f, 9.80665f + 4.3f * 9.80665f, 0.1f, 0.0f, 0.0f, true};
        assert(!eng.update(pothole, gps, t).triggered);
        t += 20;
        assert(!eng.update(calmImu(), gps, t).triggered);

        // Normal hard braking (0.6G, speed 40 -> 10 km/h) -> rejected
        EngineImuInput brake{-5.9f, 0.0f, 9.80665f, 0.0f, 0.0f, 0.0f, true};
        gps.speedKmh = 10.0;
        assert(!eng.update(brake, gps, t + 500).triggered);
    }

    // 2. Extreme impact without GPS
    {
        AccidentEngine eng;
        EngineGpsInput noGps{0.0, false};
        eng.update(calmImu(), noGps, 0);
        EngineImuInput crash{75.0f, 0.0f, 9.80665f, 1.0f, 0.0f, 0.0f, true};
        auto res = eng.update(crash, noGps, 20);
        assert(res.triggered);
        assert(res.reason == TriggerReason::HIGH_IMPACT);
    }

    // 3. Rollover with hysteresis
    {
        AccidentEngine eng;
        EngineGpsInput noGps{0.0, false};
        uint32_t t = 0;
        eng.update(calmImu(), noGps, t);
        // Tilted 70 deg around X (ay ~ 9.2, az ~ 3.3)
        EngineImuInput tilted{0.0f, 9.2f, 3.35f, 0.0f, 0.0f, 0.0f, true};
        bool triggered = false;
        for (int i = 0; i < 200; i++) {
            t += 20;
            auto r = eng.update(tilted, noGps, t);
            if (r.triggered) {
                assert(r.reason == TriggerReason::ROLLOVER);
                triggered = true;
                break;
            }
        }
        assert(triggered);
    }

    // 4. Moderate impact followed by stationary
    {
        AccidentEngine eng;
        EngineGpsInput noGps{0.0, false};
        uint32_t t = 0;
        eng.update(calmImu(), noGps, t);
        t += 20;
        EngineImuInput modImpact{29.5f, 0.0f, 9.80665f, 0.2f, 0.0f, 0.0f, true};
        assert(!eng.update(modImpact, noGps, t).triggered);

        bool statTriggered = false;
        for (int i = 0; i < 300; i++) {
            t += 20;
            auto r = eng.update(calmImu(), noGps, t);
            if (r.triggered) {
                assert(r.reason == TriggerReason::IMPACT_STATIONARY);
                statTriggered = true;
                break;
            }
        }
        assert(statTriggered);
    }

    // 5. StateManager: 15s confirmation, short-press cancel, no-response emergency, manual SOS
    {
        StateManager sm("VEHICLE_001");
        AccidentThresholds th;
        DetectionResult det{true, TriggerReason::HIGH_IMPACT, 7.2f, 7.2f, 5.0f, 30.0f};
        DetectionResult none{};

        // Trigger -> CONFIRMATION
        auto act = sm.update(1000, StateButtonInput::NONE, det, sampleCtx(), th);
        assert(sm.getState() == SystemState::CONFIRMATION);
        assert(act.startConfirmationBeeps);

        // Short press at 5s -> CANCELLED, kept in history
        act = sm.update(6000, StateButtonInput::SHORT_PRESS, none, sampleCtx(), th);
        assert(sm.getState() == SystemState::CANCELLED);
        assert(act.stopBuzzer && act.eventCommitted);
        assert(sm.getHistoryCount() == 1);
        assert(sm.getHistoryAt(0).response == DriverResponse::CANCELLED_BY_DRIVER);

        // Cooldown -> NORMAL
        sm.update(9500, StateButtonInput::NONE, none, sampleCtx(), th);
        assert(sm.getState() == SystemState::NORMAL);

        // Second trigger -> no response for 15s -> EMERGENCY
        sm.update(10000, StateButtonInput::NONE, det, sampleCtx(), th);
        assert(sm.getState() == SystemState::CONFIRMATION);
        act = sm.update(25000, StateButtonInput::NONE, none, sampleCtx(), th);
        assert(sm.getState() == SystemState::EMERGENCY);
        assert(act.startEmergencyAlert && act.eventCommitted);
        assert(sm.getHistoryCount() == 2);

        // Short press must NOT clear committed EMERGENCY
        sm.update(26000, StateButtonInput::SHORT_PRESS, none, sampleCtx(), th);
        assert(sm.getState() == SystemState::EMERGENCY);

        sm.acknowledgeAndReset();
        assert(sm.getState() == SystemState::NORMAL);

        // Long press -> MANUAL_SOS immediately
        act = sm.update(30000, StateButtonInput::LONG_PRESS, none, sampleCtx(), th);
        assert(sm.getState() == SystemState::MANUAL_SOS);
        assert(act.startEmergencyAlert && act.eventCommitted);
        assert(sm.getHistoryCount() == 3);
    }

    std::printf("ALL PHASE 3 ACCIDENT SIMULATION TESTS PASSED!\n");
    return 0;
}
