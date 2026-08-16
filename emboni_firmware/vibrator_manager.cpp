#include "vibrator_manager.h"

void vibrator_init() {
    pinMode(VIBRATOR_PIN, OUTPUT);
    digitalWrite(VIBRATOR_PIN, LOW);
}

void vibrator_on() {
    digitalWrite(VIBRATOR_PIN, HIGH);
}

void vibrator_off() {
    digitalWrite(VIBRATOR_PIN, LOW);
}

void vibrator_pulse(int count, int on_ms, int gap_ms) {
    for (int i = 0; i < count; i++) {
        digitalWrite(VIBRATOR_PIN, HIGH);
        delay(on_ms);
        digitalWrite(VIBRATOR_PIN, LOW);
        if (i < count - 1) delay(gap_ms);
    }
}

void vibrator_ready() {
    vibrator_pulse(1, 150, 0);
}

void vibrator_confirm() {
    vibrator_pulse(2, 120, 100);
}

void vibrator_caution() {
    vibrator_pulse(1, 200, 0);
}

void vibrator_warning() {
    vibrator_pulse(2, 250, 150);
}

void vibrator_danger() {
    // 5 rapid tactile buzzes for immediate hazard awareness
    for (int i = 0; i < 5; i++) {
        digitalWrite(VIBRATOR_PIN, HIGH);
        delay(120);
        digitalWrite(VIBRATOR_PIN, LOW);
        delay(80);
    }
}

void vibrator_alert(const String& severity) {
    if      (severity == "low")    vibrator_caution();
    else if (severity == "medium") vibrator_warning();
    else if (severity == "high")   vibrator_danger();
}
