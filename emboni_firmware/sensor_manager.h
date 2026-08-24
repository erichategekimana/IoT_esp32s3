#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include <Arduino.h>
#include "component_rules.h"

struct SensorData {
    int       distance_mm;       // -1 if sensor out of range
    RiskLevel risk_level;
    bool      valid;             // false if VL53L0X returned status 4 (out of range)
};

bool            sensor_init();
SensorData      sensor_read();
SensorData      sensor_get_latest();
const char*     risk_level_name(RiskLevel level);

// Returns true if this reading should trigger an immediate camera capture (e.g. Danger zone)
bool            sensor_should_capture(const SensorData& data);

#endif  // SENSOR_MANAGER_H

