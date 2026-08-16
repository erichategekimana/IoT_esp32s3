#ifndef VIBRATOR_MANAGER_H
#define VIBRATOR_MANAGER_H

#include <Arduino.h>
#include "component_rules.h"

void vibrator_init();
void vibrator_set_power(uint8_t power);
void vibrator_on(uint8_t power = VIBRATOR_POWER_MEDIUM);
void vibrator_off();
void vibrator_pulse(int count, int on_ms, int gap_ms, uint8_t power = VIBRATOR_POWER_MEDIUM);

void vibrator_ready();     // 1x short pulse (medium power)
void vibrator_confirm();   // 2x short pulse (medium power)
void vibrator_caution();   // 1x soft pulse (soft power)
void vibrator_warning();   // 2x distinct pulses (medium power)
void vibrator_danger();    // Rapid danger pulses (strong power)
void vibrator_alert(const String& severity);

#endif // VIBRATOR_MANAGER_H

