#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <cstring>
#include <esp_task_wdt.h>

#include "accident_engine.h"
#include "communication_manager.h"
#include "config.h"
#include "drivers/button_driver.h"
#include "drivers/buzzer_driver.h"
#include "drivers/gsm_manager.h"
#include "pins.h"
#include "power_manager.h"
#include "sensor_manager.h"
#include "services/call_service.h"
#include "services/local_storage.h"
#include "services/sms_service.h"
#include "state_manager.h"

namespace {
SensorManager sensors;
BuzzerDriver buzzer;
ButtonDriver button;
GsmManager gsm;
SmsService smsService;
CallService callService;
PowerManager powerManager;
LocalStorage localStorage;
CommunicationManager comm;
AccidentEngine accidentEngine;
StateManager stateManager(Config::DEVICE_ID);

uint32_t lastEngineMs = 0;
uint32_t lastTelemetryPubMs = 0;
uint32_t lastDiagMs = 0;
bool debugMode = Config::DEBUG_SERIAL_DEFAULT;
constexpr uint32_t ENGINE_INTERVAL_MS = 20;  // 50 Hz fusion loop
constexpr uint32_t TELEMETRY_PUB_INTERVAL_MS = 1000;

void scanI2cBus() {
    Serial.println("[I2C] Scanning GPIO 8 (SDA) / GPIO 9 (SCL)...");
    uint8_t found = 0;
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            const char* name = (addr == 0x68 || addr == 0x69) ? "MPU6050"
                             : (addr == 0x57) ? "MAX30102"
                             : "UNKNOWN";
            Serial.printf("[I2C] Found 0x%02X (%s)\n", addr, name);
            found++;
        }
    }
    if (found == 0) {
        Serial.println("[I2C] No I2C devices detected! Check 3.3V & SDA/SCL wiring.");
    }
}

char activeGsmEventId[32]{};
char emergencyContact[24]{};
bool detectionEnabled = true;
bool buzzerEnabled = true;
bool smsEnabled = true;
bool callEnabled = true;

StateButtonInput mapButton(ButtonEvent ev) {
    if (ev == ButtonEvent::SHORT_PRESS) return StateButtonInput::SHORT_PRESS;
    if (ev == ButtonEvent::LONG_PRESS) return StateButtonInput::LONG_PRESS;
    return StateButtonInput::NONE;
}

void applyRemoteConfig(const RemoteConfig& cfg) {
    // Never disable local safety unless explicit maintenanceMode is active
    detectionEnabled = cfg.maintenanceMode ? cfg.detectionEnabled : true;
    buzzerEnabled = cfg.buzzerEnabled;
    smsEnabled = cfg.smsEnabled;
    callEnabled = cfg.callEnabled;
    if (cfg.emergencyContact[0] != '\0') {
        snprintf(emergencyContact, sizeof(emergencyContact), "%s", cfg.emergencyContact);
    }

    AccidentThresholds th = accidentEngine.getThresholds();
    th.impactHighG = cfg.impactThresholdG;
    th.confirmationDurationMs = cfg.confirmationDurationMs;
    accidentEngine.setThresholds(th);
    localStorage.setConfigVersion(cfg.version);
    Serial.printf("[CFG] Applied v%lu (det=%s)\n",
                  static_cast<unsigned long>(cfg.version),
                  detectionEnabled ? "ON" : "MAINT_OFF");
}

void handleRemoteCommand(const RemoteCommand& cmd, const SensorSnapshot& s) {
    const SystemState st = stateManager.getState();
    if (st == SystemState::CONFIRMATION || st == SystemState::EMERGENCY || st == SystemState::MANUAL_SOS) {
        comm.queueCommandAck(cmd.commandId, "REJECTED_BUSY");
        return;
    }

    if (strcmp(cmd.type, "BUZZER_TEST") == 0) {
        buzzer.beep(2, 150, 300);
        comm.queueCommandAck(cmd.commandId, "EXECUTED");
    } else if (strcmp(cmd.type, "SENSOR_DIAGNOSTICS") == 0) {
        Serial.printf("[DIAG] MPU=%s HR=%s MQ3=%s GPS=%s\n",
                      s.mpuHealthy ? "OK" : "ERR",
                      s.max30102Healthy ? "OK" : "ERR",
                      Mq3Driver::stateToString(s.mq3.state),
                      s.gps.hasFix ? "FIX" : "NO_FIX");
        comm.queueCommandAck(cmd.commandId, "EXECUTED");
    } else if (strcmp(cmd.type, "SYNC_CONFIGURATION") == 0 ||
               strcmp(cmd.type, "REQUEST_DEVICE_STATUS") == 0) {
        comm.queueCommandAck(cmd.commandId, "EXECUTED");
    } else if (strcmp(cmd.type, "RESTART_DEVICE") == 0) {
        comm.queueCommandAck(cmd.commandId, "EXECUTED");
        delay(250);
        ESP.restart();
    } else {
        comm.queueCommandAck(cmd.commandId, "UNKNOWN_CMD");
    }
}
}  // namespace

void setup() {
    Serial.begin(Config::SERIAL_BAUD);
    const uint32_t waitStart = millis();
    while (!Serial && (millis() - waitStart < 2000)) {
    }

    Serial.println();
    Serial.printf("=== SENTINEL %s (%s) ===\n", Config::FIRMWARE_VERSION, Config::DEVICE_ID);

    snprintf(emergencyContact, sizeof(emergencyContact), "%s", Config::EMERGENCY_CONTACT_PRIMARY);

    localStorage.begin();
    powerManager.begin(PIN_BAT_ADC);
    sensors.begin();
    scanI2cBus();
    buzzer.begin(PIN_BUZZER, true);
    button.begin(PIN_BUTTON, Config::BUTTON_DEBOUNCE_MS, Config::BUTTON_LONG_PRESS_MS);
    gsm.begin(PIN_GSM_RX, PIN_GSM_TX, Config::GSM_BAUD);
    smsService.begin(&gsm);
    callService.begin(&gsm);
    comm.begin();

    Serial.println("[CMD] 'd'=Toggle 10s debug | 'c'=MQ3 cal | 'r'=Reset alert | 'x'=Clear NVS");

    StoredEvent pendingGsm{};
    if (localStorage.peekPendingGsm(pendingGsm)) {
        Serial.printf("[NVS] Recovering unsent emergency %s\n", pendingGsm.event.eventId);
        snprintf(activeGsmEventId, sizeof(activeGsmEventId), "%s", pendingGsm.event.eventId);
        smsService.queueEmergencySms(emergencyContact, pendingGsm.event);
        callService.queueEmergencyCall(emergencyContact);
    }

    buzzer.beep(2, 100, 200);

    // 8s hardware watchdog on Core 1 loop() for automatic fault recovery
    esp_task_wdt_config_t wdtCfg = {
        .timeout_ms = 8000,
        .idle_core_mask = 0,
        .trigger_panic = true,
    };
    esp_task_wdt_init(&wdtCfg);
    esp_task_wdt_add(nullptr);
}

void loop() {
    esp_task_wdt_reset();
    const uint32_t now = millis();
    powerManager.update();
    sensors.update();
    buzzer.update();
    gsm.update();
    smsService.update();
    callService.update();

    if (activeGsmEventId[0] != '\0' && smsService.getState() == DeliveryState::SENT) {
        localStorage.markGsmDispatched(activeGsmEventId);
        activeGsmEventId[0] = '\0';
    }

    char syncedId[32]{};
    if (comm.popSyncedEventId(syncedId, sizeof(syncedId))) {
        localStorage.markCloudSynced(syncedId);
        Serial.printf("[CLOUD] Synced event %s\n", syncedId);
    }

    StoredEvent pendingCloud{};
    if (localStorage.peekPendingCloud(pendingCloud)) {
        comm.submitPendingEvent(pendingCloud);
    }

    RemoteConfig rcfg{};
    if (comm.popRemoteConfig(rcfg)) {
        applyRemoteConfig(rcfg);
    }

    if (Serial.available() > 0) {
        const char cmd = static_cast<char>(Serial.read());
        if (cmd == 'd' || cmd == 'D') {
            debugMode = !debugMode;
            Serial.printf("[DEBUG] 10s verbose monitor: %s\n", debugMode ? "ON" : "OFF");
        } else if (cmd == 'c' || cmd == 'C') sensors.recalibrateMq3();
        else if (cmd == 'r' || cmd == 'R') {
            buzzer.stop();
            stateManager.acknowledgeAndReset();
            accidentEngine.reset();
        } else if (cmd == 'x' || cmd == 'X') {
            localStorage.clearAll();
        }
    }

    const StateButtonInput btn = mapButton(button.update());
    const SensorSnapshot s = sensors.getSnapshot();

    RemoteCommand rcmd{};
    if (comm.popRemoteCommand(rcmd)) {
        handleRemoteCommand(rcmd, s);
    }

    DetectionResult det{};
    if (now - lastEngineMs >= ENGINE_INTERVAL_MS) {
        lastEngineMs = now;
        if (detectionEnabled) {
            const EngineImuInput imuIn{
                s.imu.accelX, s.imu.accelY, s.imu.accelZ,
                s.imu.gyroX, s.imu.gyroY, s.imu.gyroZ,
                s.imu.valid};
            const EngineGpsInput gpsIn{s.gps.speedKmh, s.gps.isRecent};
            det = accidentEngine.update(imuIn, gpsIn, now);
        }
    }

    const StateSensorContext ctx{
        s.gps.latitude, s.gps.longitude, s.gps.isRecent, s.gps.speedKmh,
        s.heartRate.bpm, s.heartRate.signalValid, s.mq3.warningActive};

    const StateActions act = stateManager.update(
        now, btn, det, ctx, accidentEngine.getThresholds());

    if (act.startConfirmationBeeps && buzzerEnabled) buzzer.beep(5, 1000, 3000);
    if (act.stopBuzzer) buzzer.stop();

    if (act.eventCommitted) {
        localStorage.enqueue(act.committedEvent);
    }

    if (act.startEmergencyAlert) {
        if (buzzerEnabled) buzzer.beep(10, 250, 500);
        snprintf(activeGsmEventId, sizeof(activeGsmEventId), "%s", act.committedEvent.eventId);
        if (smsEnabled) smsService.queueEmergencySms(emergencyContact, act.committedEvent);
        if (callEnabled) callService.queueEmergencyCall(emergencyContact);
    }

    if (now - lastTelemetryPubMs >= TELEMETRY_PUB_INTERVAL_MS) {
        lastTelemetryPubMs = now;
        const PowerStatus pwr = powerManager.getStatus();
        const GsmStatus g = gsm.getStatus();
        const CloudStatus cs = comm.getStatus();

        TelemetrySnapshot tel{
            stateManager.getState(),
            s.gps.latitude, s.gps.longitude, s.gps.speedKmh, s.gps.isRecent, s.gps.satellites,
            s.imu.accelX, s.imu.accelY, s.imu.accelZ,
            s.imu.gyroX, s.imu.gyroY, s.imu.gyroZ,
            s.heartRate.bpm, s.heartRate.signalValid,
            s.mq3.millivolts, s.mq3.warningActive,
            pwr.voltage, pwr.percent, pwr.powerLossDetected,
            cs.wifiRssi, g.networkRegistered, g.csq,
            now / 1000};
        comm.publishTelemetry(tel);
    }

    if (debugMode && (now - lastDiagMs >= Config::DIAGNOSTIC_INTERVAL_MS)) {
        lastDiagMs = now;
        const PowerStatus pwr = powerManager.getStatus();
        const GsmStatus g = gsm.getStatus();
        const CloudStatus cs = comm.getStatus();
        const bool adminOnline = cs.lastTelemetryOk && cs.lastSyncMs > 0 && ((now - cs.lastSyncMs) < 35000);

        Serial.println("\n--- SENTINEL DEBUG (10s) ---");
        Serial.printf("STATE: %s | Uptime: %lus | NVS pending: %u\n",
                      StateManager::stateToString(stateManager.getState()),
                      static_cast<unsigned long>(now / 1000),
                      localStorage.getPendingCloudCount());
        Serial.printf("CONNECTED: MPU6050=%s | MAX30102=%s | GPS=%s | MQ3=%s | GSM_MODEM=%s\n",
                      s.mpuHealthy ? "OK" : "NO",
                      s.max30102Healthy ? "OK" : "NO",
                      (s.gps.charsProcessed > 0) ? "OK" : "NO_DATA",
                      (s.mq3.state == Mq3State::FAULT) ? "FAULT" : "OK",
                      g.modemResponding ? "OK" : "NO");
        Serial.printf("MPU6050: A=(%.2f, %.2f, %.2f) m/s2 | G=(%.2f, %.2f, %.2f) rad/s | Tilt=%.1f deg\n",
                      s.imu.accelX, s.imu.accelY, s.imu.accelZ,
                      s.imu.gyroX, s.imu.gyroY, s.imu.gyroZ, det.tiltDeg);
        Serial.printf("GPS: Fix=%s | Sats=%lu | Lat=%.6f, Lng=%.6f | Spd=%.1f km/h\n",
                      s.gps.hasFix ? "YES" : "NO",
                      static_cast<unsigned long>(s.gps.satellites),
                      s.gps.latitude, s.gps.longitude, s.gps.speedKmh);
        Serial.printf("MAX30102: Finger=%s | Valid=%s | BPM=%.1f | IR=%lu\n",
                      s.heartRate.fingerDetected ? "YES" : "NO",
                      s.heartRate.signalValid ? "YES" : "NO",
                      s.heartRate.bpm,
                      static_cast<unsigned long>(s.heartRate.irValue));
        Serial.printf("MQ3: %s | Raw=%u | mV=%d | Base=%d | Warn=%s\n",
                      Mq3Driver::stateToString(s.mq3.state),
                      s.mq3.rawAdc, s.mq3.millivolts, s.mq3.baselineMv,
                      s.mq3.warningActive ? "YES" : "NO");
        Serial.printf("POWER: %.2fV (%u%%) | Low=%s | PwrLoss=%s\n",
                      pwr.voltage, pwr.percent,
                      pwr.lowBattery ? "YES" : "NO",
                      pwr.powerLossDetected ? "YES" : "NO");
        Serial.printf("NET: WiFi=%s (IP=%s, RSSI=%ddBm) | FB_Auth=%s | AdminPanel=%s (lastSync=%lus ago)\n",
                      cs.wifiConnected ? "CONNECTED" : "DISCONNECTED",
                      cs.wifiConnected ? WiFi.localIP().toString().c_str() : "0.0.0.0",
                      cs.wifiRssi,
                      cs.firebaseAuthed ? "OK" : "NO",
                      adminOnline ? "ONLINE" : "OFFLINE",
                      cs.lastSyncMs > 0 ? static_cast<unsigned long>((now - cs.lastSyncMs) / 1000) : 0UL);
        Serial.printf("GSM: SIM=%s | Reg=%s | CSQ=%u (%ddBm) | SMS=%s\n",
                      g.simReady ? "READY" : "NO",
                      g.networkRegistered ? "YES" : "NO",
                      g.csq, g.rssiDbm,
                      SmsService::stateToString(smsService.getState()));
        Serial.println("----------------------------");
    }
}
