#ifndef COMPONENT_RULES_H
#define COMPONENT_RULES_H

// ─────────────────────────────────────────────
//  SYSTEM TIMING (milliseconds)
// ─────────────────────────────────────────────
#define SERIAL_BAUD_RATE            115200
#define SENSOR_READ_INTERVAL_MS     60     // Fast real-time local ToF loop for instant physical reflex
#define CAMERA_CAPTURE_INTERVAL_MS  2500   // Capture frame every 2.5s while ACTIVE
#define FIREBASE_PUSH_INTERVAL_MS   2000   // Push sensor telemetry every 2s
#define FIREBASE_POLL_INTERVAL_MS   800    // Poll feedback metadata every 800ms
#define VOICE_COMMAND_TIMEOUT_MS    5000   // Wait 5s for command after wake

// ─────────────────────────────────────────────
//  HARDWARE PINS
// ─────────────────────────────────────────────
#define SPEAKER_PIN   2   // D1 = GPIO 2 — Transistor-driven phone speaker (PWM audio / chimes)
#define BUZZER_PIN    3   // D2 = GPIO 3 — Active buzzer (+)
#define VIBRATOR_PIN  4   // D3 = GPIO 4 — Transistor-driven coin vibration motor

// Microphone — PDM (I2S)
#define MIC_PDM_CLK_PIN  42   // PDM Clock (I2S WS)
#define MIC_PDM_DIN_PIN  41   // PDM Data In

// VL53L0X Time-of-Flight sensor uses Wire (I2C) on D4=GPIO5 (SDA) / D5=GPIO6 (SCL)

// ─────────────────────────────────────────────
//  SPEAKER & AUDIO SETTINGS
// ─────────────────────────────────────────────
#define SPEAKER_LEDC_CHANNEL 0
#define SPEAKER_LEDC_TIMER   LEDC_TIMER_0
#define SPEAKER_SAMPLE_RATE  16000  // 16kHz High-Fidelity 8-bit mono PCM speech


// ─────────────────────────────────────────────
//  VIBRATOR PWM & POWER SETTINGS
// ─────────────────────────────────────────────
#define VIBRATOR_LEDC_CHANNEL  1
#define VIBRATOR_LEDC_TIMER    LEDC_TIMER_1
#define VIBRATOR_PWM_FREQ_HZ   1000   // 1kHz carrier for smooth tactile vibration
#define VIBRATOR_POWER_SOFT    110    // ~43% duty cycle (gentle buzz)
#define VIBRATOR_POWER_MEDIUM  160    // ~63% duty cycle (default safe medium power)
#define VIBRATOR_POWER_STRONG  200    // ~78% duty cycle (firm danger pulse)

// ─────────────────────────────────────────────
//  CAMERA SETTINGS
// ─────────────────────────────────────────────
#define CAMERA_XCLK_FREQ_HZ  20000000
#define CAMERA_JPEG_QUALITY  15        // Lower = better quality (range 0–63)
#define CAMERA_FRAME_SIZE    FRAMESIZE_QVGA // 320x240 (~15KB JPEG)

// ─────────────────────────────────────────────
//  MICROPHONE SETTINGS
// ─────────────────────────────────────────────
#define MIC_SAMPLE_RATE    16000
#define MIC_DMA_BUF_COUNT  8
#define MIC_DMA_BUF_LEN    64
#define MIC_READ_SAMPLES   512   // Samples per read call

// ─────────────────────────────────────────────
//  VOICE DETECTION THRESHOLDS
// ─────────────────────────────────────────────
#define VOICE_ENERGY_WAKE_THRESHOLD   250
#define VOICE_WAKE_CONFIRM_FRAMES     1
#define VOICE_CMD_BUFFER_SAMPLES      (MIC_SAMPLE_RATE * 2)  // 2 seconds

// ─────────────────────────────────────────────
//  DISTANCE RISK THRESHOLDS (millimeters)
// ─────────────────────────────────────────────
#define DISTANCE_DANGER_MM   500    // < 500mm  (0.5m) → DANGER  (strong vibration + alarm tone)
#define DISTANCE_WARNING_MM  800    // < 800mm  (0.8m) → WARNING (pulsed vibration + warning beep)
#define DISTANCE_CAUTION_MM  1200   // < 1200mm (1.2m) → CAUTION (gentle tactile alert)
// ≥ 1200mm → CLEAR

// ─────────────────────────────────────────────
//  ENUMS
// ─────────────────────────────────────────────
typedef enum {
    RISK_CLEAR   = 0,
    RISK_CAUTION = 1,
    RISK_WARNING = 2,
    RISK_DANGER  = 3,
    RISK_UNKNOWN = 4
} RiskLevel;

typedef enum {
    STATE_SLEEPING     = 0,  // Only voice detection active
    STATE_WAKE_CONFIRM = 1,  // Wake heard, waiting for "on"/"off"
    STATE_ACTIVE       = 2,  // Full operation: sensors + camera + Firebase
    STATE_STANDBY      = 3   // Connected, listening only, no captures
} DeviceState;

typedef enum {
    VOICE_CMD_NONE = 0,
    VOICE_CMD_ON   = 1,
    VOICE_CMD_OFF  = 2
} VoiceCommand;

#endif  // COMPONENT_RULES_H

