#include "speaker_manager.h"
#include "esp_timer.h"
#include "driver/ledc.h"

static bool _speaker_initialized = false;

// ─────────────────────────────────────────────────────────────────────────────
//  INITIALIZE SPEAKER (LEDC High-Speed PWM Engine on GPIO 2 / D1)
// ─────────────────────────────────────────────────────────────────────────────
void speaker_init() {
    pinMode(SPEAKER_PIN, OUTPUT);
    digitalWrite(SPEAKER_PIN, LOW);

    // Configure LEDC Timer 0: 64 kHz carrier frequency, 8-bit resolution (0-255)
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .duty_resolution  = LEDC_TIMER_8_BIT,
        .timer_num        = LEDC_TIMER_0,
        .freq_hz          = 64000,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    // Configure LEDC Channel 0 on SPEAKER_PIN (GPIO 2)
    ledc_channel_config_t ledc_channel = {
        .gpio_num       = SPEAKER_PIN,
        .speed_mode     = LEDC_LOW_SPEED_MODE,
        .channel        = LEDC_CHANNEL_0,
        .intr_type      = LEDC_INTR_DISABLE,
        .timer_sel      = LEDC_TIMER_0,
        .duty           = 0,
        .hpoint         = 0
    };
    ledc_channel_config(&ledc_channel);

    speaker_stop();
    _speaker_initialized = true;
    Serial.println("[SPEAKER] Initialized on D1 (GPIO 2) with thermal DC safety & 64kHz PWM.");
}

// ─────────────────────────────────────────────────────────────────────────────
//  THERMAL SAFETY: STOP SPEAKER & DRIVE PIN LOW (0V DC)
// ─────────────────────────────────────────────────────────────────────────────
void speaker_stop() {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    digitalWrite(SPEAKER_PIN, LOW);
}

void speaker_no_tone() {
    speaker_stop();
}

// ─────────────────────────────────────────────────────────────────────────────
//  TONE GENERATION (for musical chimes)
// ─────────────────────────────────────────────────────────────────────────────
void speaker_tone(uint32_t freq_hz, uint32_t duration_ms) {
    if (freq_hz == 0) {
        speaker_stop();
        return;
    }

    // Set frequency and 50% duty cycle (128 out of 255)
    ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, freq_hz);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 128);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);

    if (duration_ms > 0) {
        delay(duration_ms);
        speaker_stop();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  MUSICAL CHIMES
// ─────────────────────────────────────────────────────────────────────────────
void speaker_boot_chime() {
    Serial.println("[SPEAKER] Playing boot chime (C5 -> E5 -> G5)...");
    speaker_tone(523, 140); // C5
    delay(20);
    speaker_tone(659, 140); // E5
    delay(20);
    speaker_tone(784, 260); // G5
    delay(40);
    speaker_stop();
}

void speaker_ready_chime() {
    speaker_tone(880, 90); // A5
    delay(30);
    speaker_tone(1175, 160); // D6
    delay(30);
    speaker_stop();
}

void speaker_alert_tone() {
    speaker_tone(1000, 100);
    delay(30);
    speaker_stop();
}

// ─────────────────────────────────────────────────────────────────────────────
//  PLAY RAW 8-BIT UNSIGNED MONO PCM SPEECH (16kHz High-Fidelity 128kHz PWM Engine)
// ─────────────────────────────────────────────────────────────────────────────
void speaker_play_pcm(const uint8_t* pcm_data, size_t length, uint32_t sample_rate) {
    if (!pcm_data || length == 0) return;

    Serial.printf("[SPEAKER] Playing high-fidelity speech audio (%zu bytes @ %u Hz)...\n", length, sample_rate);

    // Set high-speed 128kHz carrier frequency (8x oversampling over 16kHz to eliminate PWM aliasing noise)
    ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, 128000);

    // Exact 64-bit microsecond clock synchronization
    int64_t start_time_us = esp_timer_get_time();

    for (size_t i = 0; i < length; i++) {
        uint8_t sample = pcm_data[i];

        // Modulate 128kHz PWM duty cycle directly with audio sample (0-255)
        ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, sample);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);

        // Exact integer microsecond target calculation (zero float jitter)
        int64_t target_us = start_time_us + ((int64_t)(i + 1) * 1000000LL) / (int64_t)sample_rate;
        int64_t wait_us = target_us - esp_timer_get_time();
        if (wait_us > 0) {
            delayMicroseconds((uint32_t)wait_us);
        }
    }

    // Thermal safety: Immediately stop PWM and lock pin strictly to 0V LOW
    speaker_stop();
    Serial.println("[SPEAKER] Speech playback completed.");
}



