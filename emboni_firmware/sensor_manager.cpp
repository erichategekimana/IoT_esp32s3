#include "sensor_manager.h"
#include <Wire.h>
#include "Adafruit_VL53L0X.h"

static Adafruit_VL53L0X lox;
static bool lox_ready = false;
static SensorData _latest_sensor = { -1, RISK_UNKNOWN, false };
static portMUX_TYPE _sensor_mux = portMUX_INITIALIZER_UNLOCKED;

bool sensor_init() {
    // VL53L0X Time-of-Flight Sensor over I2C — XIAO ESP32-S3: D4=GPIO5 (SDA), D5=GPIO6 (SCL)
    Wire.begin(5, 6);   // SDA=GPIO5, SCL=GPIO6
    delay(10);          // Let the bus and VL53L0X power rail settle

    if (!lox.begin()) {
        Serial.println("[SENSOR] ERROR: VL53L0X init failed. Check D4(SDA)/D5(SCL) wiring.");
        lox_ready = false;
        return false;
    }

    lox.configSensor(Adafruit_VL53L0X::VL53L0X_SENSE_LONG_RANGE);
    lox_ready = true;
    Serial.println("[SENSOR] VL53L0X Time-of-Flight sensor ready (Long Range mode up to 2m).");
    return true;
}

SensorData sensor_read() {
    SensorData data = { -1, RISK_UNKNOWN, false };

    // ── Read VL53L0X Time-of-Flight Sensor ────────────────────────────────────
    if (lox_ready) {
        VL53L0X_RangingMeasurementData_t measure;
        lox.rangingTest(&measure, false);

        if (measure.RangeStatus != 4) {  // 4 = out of range
            data.distance_mm = measure.RangeMilliMeter;
            data.valid = true;
        }
    }

    // ── Determine Risk Level from Distance ────────────────────────────────────
    if (!data.valid || data.distance_mm <= 0) {
        data.risk_level = RISK_UNKNOWN;
    } else if (data.distance_mm < DISTANCE_DANGER_MM) {
        // < 500mm: DANGER (immediate hazard / imminent bump)
        data.risk_level = RISK_DANGER;
    } else if (data.distance_mm < DISTANCE_WARNING_MM) {
        // 500–800mm: WARNING (approaching close obstacle)
        data.risk_level = RISK_WARNING;
    } else if (data.distance_mm < DISTANCE_CAUTION_MM) {
        // 800–1200mm: CAUTION (distant obstacle detected)
        data.risk_level = RISK_CAUTION;
    } else {
        // ≥ 1200mm: CLEAR
        data.risk_level = RISK_CLEAR;
    }

    portENTER_CRITICAL(&_sensor_mux);
    _latest_sensor = data;
    portEXIT_CRITICAL(&_sensor_mux);

    return data;
}

SensorData sensor_get_latest() {
    SensorData copy;
    portENTER_CRITICAL(&_sensor_mux);
    copy = _latest_sensor;
    portEXIT_CRITICAL(&_sensor_mux);
    return copy;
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
    // Trigger an immediate camera capture on critical danger events
    return (data.risk_level == RISK_DANGER);
}

