/*
 * emboni_firmware.ino
 * E-Mboni — AI-Powered Assistive Navigation Device
 * Main sketch: setup() + FreeRTOS real-time reflex engine & async cloud loop
 *
 * Hardware: Seeed Studio XIAO ESP32-S3 Sense
 * Peripherals:
 *   - D1 (GPIO 2): Speaker (LEDC High-Speed PWM Audio + Chimes)
 *   - D2 (GPIO 3): Buzzer (+)
 *   - D3 (GPIO 4): Vibrator (Haptic Motor)
 *   - D4 (GPIO 5): VL53L0X SDA (I2C)
 *   - D5 (GPIO 6): VL53L0X SCL (I2C)
 *
 * Author: E-Mboni Project
 */

#include <Arduino.h>
#include <WiFi.h>

#include "component_rules.h"
#include "buzzer_manager.h"
#include "vibrator_manager.h"
#include "speaker_manager.h"
#include "sensor_manager.h"
#include "camera_manager.h"
#include "mic_manager.h"
#include "voice_controller.h"
#include "firebase_manager.h"
#include "firebase_config.h"

// ─────────────────────────────────────────────────────────────────────────────
//  GLOBAL STATE
// ─────────────────────────────────────────────────────────────────────────────
static DeviceState device_state         = STATE_SLEEPING;
static DeviceState prev_state           = STATE_SLEEPING;

// FreeRTOS Task & Sync Handles
static TaskHandle_t sensor_task_handle  = NULL;
static volatile bool force_camera_capture = false;

// millis() timers (non-blocking for cloud & AI tasks)
static uint32_t last_camera_capture     = 0;
static uint32_t last_firebase_push      = 0;
static uint32_t last_feedback_poll      = 0;

// ─────────────────────────────────────────────────────────────────────────────
//  WIFI CONNECT
// ─────────────────────────────────────────────────────────────────────────────
static void wifi_connect() {
    Serial.printf("[WIFI] Connecting to \"%s\"", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    WiFi.setSleep(false);

    int tries = 0;
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        if (++tries > 40) {
            Serial.println("\n[WIFI] FAILED — rebooting in 3s");
            delay(3000);
            ESP.restart();
        }
    }
    Serial.printf("\n[WIFI] Connected. IP: %s  RSSI: %ddBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
}

// ─────────────────────────────────────────────────────────────────────────────
//  SET DEVICE STATE
// ─────────────────────────────────────────────────────────────────────────────
static void set_state(DeviceState new_state) {
    if (new_state == device_state) return;
    prev_state   = device_state;
    device_state = new_state;

    const char* names[] = { "sleeping", "wake_confirm", "active", "standby" };
    Serial.printf("[STATE] %s → %s\n", names[prev_state], names[new_state]);
    firebase_push_device_state(names[new_state]);
}

// ─────────────────────────────────────────────────────────────────────────────
//  REAL-TIME SENSOR REFLEX TASK (Runs independently on Core 0 via FreeRTOS)
//  Ensures instant obstacle reflexes (< 50ms) without waiting for WiFi / Firebase / AI
// ─────────────────────────────────────────────────────────────────────────────
static void sensor_reflex_task(void* pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xFrequency = pdMS_TO_TICKS(SENSOR_READ_INTERVAL_MS);

    for (;;) {
        if (device_state == STATE_ACTIVE) {
            SensorData data = sensor_read();

            if (data.valid) {
                // Instant local hardware reflex:
                // - LOW Risk (Caution < 1200mm): ONLY 1x small buzzer beep. NO vibration.
                // - MEDIUM Risk (Warning < 800mm): 2 spikes buzzer + 2 spikes medium vibrator.
                // - HIGH Risk (Danger < 500mm): High risk buzzer alarm + high power strong vibration.
                switch (data.risk_level) {
                    case RISK_DANGER:
                        Serial.printf("[REFLEX] DANGER! Obstacle at %d mm -> High Power Vibration + Danger Buzzer\n", data.distance_mm);
                        vibrator_danger();
                        buzzer_danger();
                        break;
                    case RISK_WARNING:
                        Serial.printf("[REFLEX] WARNING! Obstacle at %d mm -> 2 Spikes Vibration + Warning Buzzer\n", data.distance_mm);
                        vibrator_warning();
                        buzzer_warning();
                        break;
                    case RISK_CAUTION:
                        Serial.printf("[REFLEX] CAUTION! Obstacle at %d mm -> Small Buzzer Only (No Vibration)\n", data.distance_mm);
                        buzzer_caution();
                        break;
                    default:
                        vibrator_off();
                        break;
                }

                // If obstacle enters danger zone, request immediate visual frame capture
                if (sensor_should_capture(data)) {
                    force_camera_capture = true;
                }
            }
        } else {
            vibrator_off();
        }

        vTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  SETUP
// ─────────────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(SERIAL_BAUD_RATE);

    // Wait up to 3s for Serial Monitor
    unsigned long t = millis();
    while (!Serial && (millis() - t < 3000));

    Serial.println("\n╔═══════════════════════════════════════════════╗");
    Serial.println("║   E-Mboni Assistive Navigation Starting...    ║");
    Serial.println("╚═══════════════════════════════════════════════╝");

    // Initialize all actuators with thermal DC protection (hold LOW on boot)
    pinMode(SPEAKER_PIN, OUTPUT);
    digitalWrite(SPEAKER_PIN, LOW);
    speaker_init();
    buzzer_init();
    vibrator_init();

    // Boot sequence: clean musical chime (no unnecessary vibration during boot)
    speaker_boot_chime();
    speaker_stop();
    delay(60);

    // 1. Wi-Fi
    wifi_connect();

    // 2. Firebase
    if (!firebase_init()) {
        Serial.println("[BOOT] Firebase failed — continuing in offline sensor mode.");
    }

    // 3. Camera
    if (!camera_init()) {
        Serial.println("[BOOT] Camera failed — visual frames disabled.");
    }

    // 4. Sensors (VL53L0X Time-of-Flight)
    if (!sensor_init()) {
        Serial.println("[BOOT] VL53L0X init failed — distance telemetry disabled.");
    } else {
        // Start dedicated real-time sensor reflex task on Core 0
        // Priority 2 ensures instant preemption and execution independent of WiFi / Firebase
        xTaskCreatePinnedToCore(
            sensor_reflex_task,
            "reflex_task",
            4096,
            NULL,
            2,
            &sensor_task_handle,
            0 // Pin to Core 0 (leaving Core 1 for Arduino loop / networking)
        );
        Serial.println("[BOOT] Real-time sensor reflex task launched on Core 0.");
    }

    // 5. Ready notification: rising melodic ping + active beep confirmation
    speaker_ready_chime();
    speaker_stop();
    delay(60);
    buzzer_active();
    set_state(STATE_ACTIVE);

    Serial.println("[BOOT] E-Mboni ready & ACTIVE. Real-time safety engine running.");
    Serial.println("───────────────────────────────────────────────────────────────");
}

// ─────────────────────────────────────────────────────────────────────────────
//  LOOP (Runs on Core 1: Background Cloud Sync, Camera & AI Processing)
// ─────────────────────────────────────────────────────────────────────────────
void loop() {
    uint32_t now = millis();

    // ── ACTIVE State Operations (Continuous background cloud & AI sync) ───────
    if (device_state == STATE_ACTIVE) {
        SensorData latest_sensor = sensor_get_latest();

        // ── 1. Push Sensor Telemetry to Firebase (every 2s) ────────────────────
        if ((now - last_firebase_push) >= FIREBASE_PUSH_INTERVAL_MS) {
            last_firebase_push = now;
            if (latest_sensor.valid) {
                firebase_push_sensor(latest_sensor);
            }
        }

        // ── 2. Camera Frame Capture & Cloud Push (every 2.5s or on danger reflex)
        if (force_camera_capture || ((now - last_camera_capture) >= CAMERA_CAPTURE_INTERVAL_MS)) {
            force_camera_capture = false;
            last_camera_capture = now;
            camera_fb_t* fb = camera_capture();
            if (fb) {
                String fid = firebase_push_frame(fb, latest_sensor.distance_mm);
                camera_release(fb);
                if (fid.length() > 0) {
                    Serial.printf("[CAMERA] Frame ID: %s uploaded to Firebase.\n", fid.c_str());
                }
            }
        }

        // ── 3. TIER 2: Poll AI Feedback & Play Speech via Speaker (every 800ms) ───
        if ((now - last_feedback_poll) >= FIREBASE_POLL_INTERVAL_MS) {
            last_feedback_poll = now;
            FeedbackData fb_data = firebase_poll_feedback();

            if (fb_data.is_new) {
                Serial.printf("\n═══════════════════════════════════════════════\n");
                Serial.printf("[AI FEEDBACK] \"%s\" [Severity: %s]\n",
                              fb_data.message.c_str(), fb_data.severity.c_str());
                Serial.printf("═══════════════════════════════════════════════\n");

                // 1. Trigger coordinated cues:
                // - Low severity: ONLY 1x small buzzer. NO vibration.
                // - Medium severity: 2 spikes buzzer + 2 spikes medium vibrator.
                // - High severity: High risk buzzer + high power vibrator.
                if (fb_data.severity == "low") {
                    buzzer_caution();
                } else if (fb_data.severity == "medium") {
                    buzzer_warning();
                    vibrator_warning();
                    vibrator_off();
                    delay(60); // Settle gap before speech
                } else if (fb_data.severity == "high") {
                    buzzer_danger();
                    vibrator_danger();
                    vibrator_off();
                    delay(60); // Settle gap before speech
                }

                // 2. Fetch and play spoken audio directly on the transistor speaker (D1)
                if (fb_data.audio_ready) {
                    size_t pcm_len = 0;
                    uint8_t* pcm_buf = firebase_fetch_audio(&pcm_len);

                    if (pcm_buf && pcm_len > 0) {
                        // Modulate 16kHz PCM directly to speaker pin D1 (while vibrator is strictly OFF)
                        speaker_play_pcm(pcm_buf, pcm_len, SPEAKER_SAMPLE_RATE);
                        speaker_stop();
                        
                        // Immediately free memory from PSRAM/Heap to prevent storage buildup
                        free(pcm_buf);
                    }
                }
            }
        }
    }

    // ── 4. WiFi Watchdog ──────────────────────────────────────────────────────
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WIFI] Disconnected — reconnecting...");
        wifi_connect();
    }
}
