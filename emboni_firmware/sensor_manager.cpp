#include "sensor_manager.h"
#include <Wire.h>
#include "Adafruit_VL53L0X.h"

static Adafruit_VL53L0X lox;
static bool lox_ready = false;

bool sensor_init() {
    // PIR is a simple digital input
    pinMode(PIR_PIN, INPUT);

    // VL53L0X over I2C — XIAO ESP32-S3: D4=GPIO5 (SDA), D5=GPIO6 (SCL)
    // Pass pins explicitly — Wire.begin() with no args can pick wrong defaults
    // on ESP32 Arduino core 3.x depending on the board variant selected.
    Wire.begin(5, 6);   // SDA=GPIO5, SCL=GPIO6
    delay(10);          // Let the bus and VL53L0X power rail settle

    if (!lox.begin()) {
        Serial.println("[SENSOR] ERROR: VL53L0X init failed. Check D4(SDA)/D5(SCL) wiring.");
        lox_ready = false;
        return false;
    }

    lox.configSensor(Adafruit_VL53L0X::VL53L0X_SENSE_LONG_RANGE);
    lox_ready = true;
    Serial.println("[SENSOR] VL53L0X ready (Long Range mode up to 2m). PIR ready.");
    return true;
}

SensorData sensor_read() {
    SensorData data = { -1, false, RISK_UNKNOWN, false };

    // ── Read PIR ──────────────────────────────────────────────────────────────
    data.motion_detected = (digitalRead(PIR_PIN) == HIGH);

    // ── Read VL53L0X ──────────────────────────────────────────────────────────
    if (lox_ready) {
        VL53L0X_RangingMeasurementData_t measure;
        lox.rangingTest(&measure, false);

        if (measure.RangeStatus != 4) {  // 4 = out of range
            data.distance_mm = measure.RangeMilliMeter;
            data.valid = true;
        }
    }

    // ── Determine risk level ───────────────────────────────────────────────────
    if (!data.valid) {
        data.risk_level = RISK_UNKNOWN;
    } else if (data.distance_mm < DISTANCE_DANGER_MM) {
        // < 50cm: always DANGER regardless of motion
        data.risk_level = RISK_DANGER;
    } else if (data.distance_mm < DISTANCE_WARNING_MM) {
        // 50–100cm: WARNING; escalate to DANGER if motion also detected
        data.risk_level = data.motion_detected ? RISK_DANGER : RISK_WARNING;
    } else if (data.distance_mm < DISTANCE_CAUTION_MM) {
        // 100–200cm: CAUTION; escalate to WARNING if motion also detected
        data.risk_level = data.motion_detected ? RISK_WARNING : RISK_CAUTION;
    } else {
        // > 200cm: CLEAR; elevate to CAUTION if motion detected nearby
        data.risk_level = data.motion_detected ? RISK_CAUTION : RISK_CLEAR;
    }

    return data;
}

const char* risk_level_name(RiskLevel level) {
    switch (level) {
        case RISK_CLEAR:   return "clear";
        case RISK_CAUTION: return "caution";
        case RISK_WARNING: return "warning";
        case RISK_DANGER:  return "danger";
        default:           return "unknown";
    }
}

bool sensor_should_capture(const SensorData& data) {
    // Trigger an immediate camera capture on serious events
    return (data.risk_level == RISK_DANGER) ||
           (data.risk_level == RISK_WARNING && data.motion_detected);
}
