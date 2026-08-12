#include "buzzer_manager.h"

void buzzer_init() {
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);
}

void buzzer_beep(int times, int on_ms, int gap_ms) {
    for (int i = 0; i < times; i++) {
        digitalWrite(BUZZER_PIN, HIGH);
        delay(on_ms);
        digitalWrite(BUZZER_PIN, LOW);
        if (i < times - 1) delay(gap_ms);
    }
}

// ─── Named patterns ─────────────────────────────────────────────────────────

void buzzer_ready()   { buzzer_beep(1, 100, 0); }           // 1× short
void buzzer_confirm() { buzzer_beep(2, 100, 100); }         // 2× short
void buzzer_active()  { buzzer_beep(3,  80,  80); }         // 3× fast
void buzzer_standby() { buzzer_beep(1, 600, 0); }           // 1× long
void buzzer_caution() { buzzer_beep(1, 150, 0); }           // 1× short
void buzzer_warning() { buzzer_beep(2, 200, 150); }         // 2× medium

void buzzer_danger() {
    // 8 rapid pulses — immediate stop signal
    for (int i = 0; i < 8; i++) {
        digitalWrite(BUZZER_PIN, HIGH);
        delay(70);
        digitalWrite(BUZZER_PIN, LOW);
        delay(50);
    }
}

void buzzer_feedback(const String& severity) {
    if      (severity == "low")    buzzer_caution();
    else if (severity == "medium") buzzer_warning();
    else if (severity == "high")   buzzer_danger();
}
