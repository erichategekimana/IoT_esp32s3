#include "vibrator_manager.h"
#include "driver/ledc.h"

// ─────────────────────────────────────────────────────────────────────────────
//  INITIALIZE VIBRATOR (LEDC PWM on Timer 1 / Channel 1 on GPIO 4 / D3)
// ─────────────────────────────────────────────────────────────────────────────
void vibrator_init() {
    pinMode(VIBRATOR_PIN, OUTPUT);
    digitalWrite(VIBRATOR_PIN, LOW);

    // Configure LEDC Timer 1: 1 kHz carrier frequency, 8-bit resolution (0-255)
    ledc_timer_config_t timer_conf = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .duty_resolution  = LEDC_TIMER_8_BIT,
        .timer_num        = VIBRATOR_LEDC_TIMER,
        .freq_hz          = VIBRATOR_PWM_FREQ_HZ,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&timer_conf);

    // Configure LEDC Channel 1 on VIBRATOR_PIN (GPIO 4)
    ledc_channel_config_t ch_conf = {
        .gpio_num       = VIBRATOR_PIN,
        .speed_mode     = LEDC_LOW_SPEED_MODE,
        .channel        = (ledc_channel_t)VIBRATOR_LEDC_CHANNEL,
        .intr_type      = LEDC_INTR_DISABLE,
        .timer_sel      = VIBRATOR_LEDC_TIMER,
        .duty           = 0,
        .hpoint         = 0
    };
    ledc_channel_config(&ch_conf);

    vibrator_off();
    Serial.println("[VIBRATOR] Initialized on D3 (GPIO 4) with PWM power control (Default: MEDIUM).");
}

void vibrator_set_power(uint8_t power) {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)VIBRATOR_LEDC_CHANNEL, power);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)VIBRATOR_LEDC_CHANNEL);
}

void vibrator_on(uint8_t power) {
    vibrator_set_power(power);
}

void vibrator_off() {
    vibrator_set_power(0);
}

void vibrator_pulse(int count, int on_ms, int gap_ms, uint8_t power) {
    for (int i = 0; i < count; i++) {
        vibrator_set_power(power);
        delay(on_ms);
        vibrator_off();
        if (i < count - 1) delay(gap_ms);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  TACTILE ALERT PATTERNS
// ─────────────────────────────────────────────────────────────────────────────
void vibrator_ready() {
    vibrator_pulse(1, 100, 0, VIBRATOR_POWER_MEDIUM);
}

void vibrator_confirm() {
    vibrator_pulse(2, 80, 60, VIBRATOR_POWER_MEDIUM);
}

void vibrator_caution() {
    // Low risk: NO vibration (only buzzer sounds)
    vibrator_off();
}

void vibrator_warning() {
    // Medium risk: 2x distinct medium spikes (~63% power)
    vibrator_pulse(2, 140, 90, VIBRATOR_POWER_MEDIUM);
}

void vibrator_danger() {
    // High risk: 4x rapid strong power pulses (~78% power)
    for (int i = 0; i < 4; i++) {
        vibrator_set_power(VIBRATOR_POWER_STRONG);
        delay(110);
        vibrator_off();
        delay(60);
    }
}

void vibrator_alert(const String& severity) {
    if      (severity == "low")    vibrator_caution();  // No vibration for low risk
    else if (severity == "medium") vibrator_warning();  // 2 spikes medium power
    else if (severity == "high")   vibrator_danger();   // High power danger vibration
}


