#ifndef VIBRATOR_MANAGER_H
#define VIBRATOR_MANAGER_H

#include <Arduino.h>
#include "component_rules.h"

void vibrator_init();
void vibrator_pulse(int count, int on_ms, int gap_ms);
void vibrator_on();
void vibrator_off();

void vibrator_ready();     // 1x short pulse
void vibrator_confirm();   // 2x short pulse
void vibrator_caution();   // 1x medium pulse
void vibrator_warning();   // 2x distinct pulses
void vibrator_danger();    // Continuous rapid vibration pulses
void vibrator_alert(const String& severity);

#endif // VIBRATOR_MANAGER_H
