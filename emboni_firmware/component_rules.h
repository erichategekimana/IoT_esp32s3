#ifndef COMPONENT_RULES_H
#define COMPONENT_RULES_H

// ─────────────────────────────────────────────
//  SYSTEM TIMING (milliseconds)
// ─────────────────────────────────────────────
#define SERIAL_BAUD_RATE            115200
#define SENSOR_READ_INTERVAL_MS     2000   // Read VL53L0X + PIR every 2s
#define CAMERA_CAPTURE_INTERVAL_MS  5000   // Capture frame every 5s while ACTIVE
#define FIREBASE_PUSH_INTERVAL_MS   3000   // Push sensor data to Firebase every 3s
#define FIREBASE_POLL_INTERVAL_MS   3500   // Poll /feedback/latest every 3.5s
#define VOICE_COMMAND_TIMEOUT_MS    5000   // Wait 5s for command after wake

// ─────────────────────────────────────────────
//  HARDWARE PINS
// ─────────────────────────────────────────────
#define BUZZER_PIN  3   // D2 = GPIO 3 — Active buzzer
#define PIR_PIN     2   // D1 = GPIO 2 — PIR motion sensor OUT

// Microphone — PDM (I2S)
#define MIC_PDM_CLK_PIN  42   // PDM Clock (I2S WS)
#define MIC_PDM_DIN_PIN  41   // PDM Data In

// VL53L0X uses Wire (I2C) on D4=GPIO5 (SDA) / D5=GPIO6 (SCL) — default Wire pins

// ─────────────────────────────────────────────
//  CAMERA SETTINGS
// ─────────────────────────────────────────────
#define CAMERA_XCLK_FREQ_HZ  20000000
#define CAMERA_JPEG_QUALITY  15        // Lower = better quality (range 0–63) (15 = ~2.5KB, fast upload)
// FRAMESIZE_QVGA = 320x240 — good balance: ~15KB JPEG, fast upload
#define CAMERA_FRAME_SIZE    FRAMESIZE_QVGA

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
// RMS energy threshold to detect a loud sound (wake trigger).
// Tune this value: increase if false triggers, decrease if misses.
#define VOICE_ENERGY_WAKE_THRESHOLD   250
// How many consecutive loud frames needed to confirm wake (1 = instant clap detection)
#define VOICE_WAKE_CONFIRM_FRAMES     1
// After wake, how many samples to record for command audio buffer
#define VOICE_CMD_BUFFER_SAMPLES      (MIC_SAMPLE_RATE * 2)  // 2 seconds

// ─────────────────────────────────────────────
//  DISTANCE RISK THRESHOLDS (millimeters)
// ─────────────────────────────────────────────
#define DISTANCE_DANGER_MM   500    // < 50cm  → DANGER
#define DISTANCE_WARNING_MM  1000   // < 100cm → WARNING
#define DISTANCE_CAUTION_MM  2000   // < 200cm → CAUTION
// ≥ 200cm → CLEAR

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
