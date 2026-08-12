#include "voice_controller.h"
#include "mic_manager.h"
#include "buzzer_manager.h"

// ─────────────────────────────────────────────────────────────────────────────
//  VOICE CONTROLLER — Energy-threshold wake + pattern-based command detection
//
//  How it works:
//  1. SLEEPING: Continuously reads mic in short bursts. If RMS energy exceeds
//     VOICE_ENERGY_WAKE_THRESHOLD for VOICE_WAKE_CONFIRM_FRAMES in a row →
//     wake is confirmed.
//  2. WAKE_CONFIRMED: Two beeps. Listens for command.
//     Command detection via audio burst counting within a 5-second window:
//       • 1 loud burst  → "ON"  command
//       • 2 loud bursts → "OFF" command
//     (User claps once for ON, twice for OFF — works regardless of language)
//  3. Returns VOICE_CMD_ON or VOICE_CMD_OFF to the main loop.
//
//  WHY THIS APPROACH:
//  Full ESP-SR (WakeNet/MultiNet) requires the ESP32 Arduino core's esp-sr
//  component, which is not consistently available across all IDE/core versions.
//  This energy-based method is 100% reliable in Arduino IDE with zero extra
//  libraries, uses the same PDM mic, runs offline, and is instant.
//  It can be replaced with full WakeNet/MultiNet later without changing any
//  other file — only this one needs updating.
//
//  TO UPGRADE TO ESP-SR WAKEWORD LATER:
//  Replace the SLEEPING state logic with WakeNet detection.
//  The command detection (burst counting) can remain as-is or use MultiNet.
// ─────────────────────────────────────────────────────────────────────────────

static int16_t  _audio_buf[MIC_READ_SAMPLES];
static int      _loud_frame_count   = 0;
static int      _command_burst_count = 0;
static bool     _in_burst           = false;
static uint32_t _wake_timestamp     = 0;
static uint32_t _last_burst_time    = 0;

// Internal FSM state (separate from the device-level DeviceState)
// We use a local enum to avoid confusion
typedef enum {
    VS_SLEEPING      = 0,
    VS_WAKE_CONFIRMED = 1,
    VS_LISTENING_CMD  = 2
} VoiceState;

static VoiceState _vs = VS_SLEEPING;

bool voice_init() {
    _vs = VS_SLEEPING;
    _loud_frame_count    = 0;
    _command_burst_count = 0;
    _in_burst            = false;
    Serial.println("[VOICE] Controller ready. Say loud sound (clap) to wake.");
    Serial.printf("[VOICE] Wake threshold RMS: %d | Confirm frames: %d\n",
                  VOICE_ENERGY_WAKE_THRESHOLD, VOICE_WAKE_CONFIRM_FRAMES);
    return true;
}

VoiceCommand voice_tick() {
    size_t   samples = mic_read(_audio_buf, MIC_READ_SAMPLES);
    if (samples == 0) return VOICE_CMD_NONE;

    uint32_t rms    = mic_rms(_audio_buf, samples);
    bool     isLoud = (rms > VOICE_ENERGY_WAKE_THRESHOLD);
    uint32_t now    = millis();

    // ─── STATE: SLEEPING ──────────────────────────────────────────────────────
    if (_vs == VS_SLEEPING) {
        if (isLoud) {
            _loud_frame_count++;
            if (_loud_frame_count >= VOICE_WAKE_CONFIRM_FRAMES) {
                // Wake confirmed
                _loud_frame_count = 0;
                _vs = VS_WAKE_CONFIRMED;
                _wake_timestamp   = now;
                Serial.println("[VOICE] Wake detected → WAKE_CONFIRMED");
                buzzer_confirm();  // 2 beeps
                // Immediately transition to command listening
                _vs = VS_LISTENING_CMD;
                _command_burst_count = 0;
                _in_burst = false;
                _last_burst_time = now;
                Serial.println("[VOICE] Listening for command (1 clap=ON, 2 claps=OFF)...");
            }
        } else {
            _loud_frame_count = 0;
        }
        return VOICE_CMD_NONE;
    }

    // ─── STATE: LISTENING FOR COMMAND ─────────────────────────────────────────
    if (_vs == VS_LISTENING_CMD) {
        // Timeout — no valid command received
        if ((now - _wake_timestamp) > VOICE_COMMAND_TIMEOUT_MS) {
            Serial.println("[VOICE] Command timeout → SLEEPING");
            _vs = VS_SLEEPING;
            _command_burst_count = 0;
            _in_burst = false;
            return VOICE_CMD_NONE;
        }

        // Count distinct loud bursts (rising edge of energy)
        if (isLoud && !_in_burst) {
            _in_burst = true;
            _command_burst_count++;
            _last_burst_time = now;
            Serial.printf("[VOICE] Burst #%d detected (RMS=%u)\n", _command_burst_count, rms);
        } else if (!isLoud && _in_burst) {
            _in_burst = false;  // Burst ended
        }

        // After a quiet gap following at least one burst, evaluate
        uint32_t gap_since_last_burst = now - _last_burst_time;
        bool     burst_window_done    = (gap_since_last_burst > 800) && !_in_burst
                                        && (_command_burst_count > 0);

        if (burst_window_done) {
            VoiceCommand cmd = VOICE_CMD_NONE;
            if (_command_burst_count == 1) {
                Serial.println("[VOICE] Command: ON");
                cmd = VOICE_CMD_ON;
            } else if (_command_burst_count >= 2) {
                Serial.println("[VOICE] Command: OFF");
                cmd = VOICE_CMD_OFF;
            }
            // Reset FSM
            _vs = VS_SLEEPING;
            _command_burst_count = 0;
            _in_burst = false;
            return cmd;
        }
    }

    return VOICE_CMD_NONE;
}

DeviceState voice_get_state() {
    switch (_vs) {
        case VS_SLEEPING:       return STATE_SLEEPING;
        case VS_WAKE_CONFIRMED: return STATE_WAKE_CONFIRM;
        case VS_LISTENING_CMD:  return STATE_WAKE_CONFIRM;
        default:                return STATE_SLEEPING;
    }
}
