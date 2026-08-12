#ifndef BUZZER_MANAGER_H
#define BUZZER_MANAGER_H

#include <Arduino.h>
#include "component_rules.h"

void buzzer_init();
void buzzer_beep(int times, int on_ms, int gap_ms);

// ─── Named patterns ─────────────────────────
void buzzer_ready();     // 1× short   — boot complete, device ready
void buzzer_confirm();   // 2× short   — wake word detected
void buzzer_active();    // 3× fast    — system is now ACTIVE
void buzzer_standby();   // 1× long    — system going STANDBY
void buzzer_caution();   // 1× short   — mild obstacle (CAUTION level)
void buzzer_warning();   // 2× medium  — closer obstacle (WARNING level)
void buzzer_danger();    // Rapid pulse — immediate hazard (DANGER level)

// Driven by AI feedback severity string ("low" / "medium" / "high")
void buzzer_feedback(const String& severity);

#endif  // BUZZER_MANAGER_H
