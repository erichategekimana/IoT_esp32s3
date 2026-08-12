#include "voice_controller.h"
#include "mic_manager.h"
#include "buzzer_manager.h"

// ─────────────────────────────────────────────────────────────────────────────
//  VOICE CONTROLLER — Energy-threshold wake + instant clap trigger
// ─────────────────────────────────────────────────────────────────────────────

static int16_t  _audio_buf[MIC_READ_SAMPLES];
static uint32_t _last_trigger_time = 0;
static uint32_t _last_diag_print   = 0;

bool voice_init() {
    _last_trigger_time   = 0;
    _last_diag_print     = 0;
    Serial.println("[VOICE] Controller ready. Say loud sound (clap) to wake.");
    Serial.printf("[VOICE] Wake threshold RMS: %d | Instant trigger: enabled\n",
                  VOICE_ENERGY_WAKE_THRESHOLD);
    return true;
}

VoiceCommand voice_tick() {
    size_t samples = mic_read(_audio_buf, MIC_READ_SAMPLES);
    if (samples == 0) return VOICE_CMD_NONE;

    uint32_t rms    = mic_rms(_audio_buf, samples);
    uint32_t now    = millis();
    bool     isLoud = (rms > VOICE_ENERGY_WAKE_THRESHOLD);

    // Live diagnostics: Print RMS when sound is detected or periodically for baseline
    if (isLoud) {
        Serial.printf("[MIC] Sound detected — RMS: %u (Threshold: %d)\n", rms, VOICE_ENERGY_WAKE_THRESHOLD);
    } else if ((now - _last_diag_print) > 4000) {
        _last_diag_print = now;
        Serial.printf("[MIC] Ambient RMS baseline: %u (Threshold: %d)\n", rms, VOICE_ENERGY_WAKE_THRESHOLD);
    }

    // Debounce (1.5s) to prevent multiple triggers from acoustic reverberation of a single clap
    if ((now - _last_trigger_time) < 1500) {
        return VOICE_CMD_NONE;
    }

    if (isLoud) {
        _last_trigger_time = now;
        Serial.printf("[VOICE] Clap / Loud sound detected (RMS=%u) → Triggering Wake / Toggle!\n", rms);
        return VOICE_CMD_ON;
    }

    return VOICE_CMD_NONE;
}

DeviceState voice_get_state() {
    return STATE_SLEEPING;
}
