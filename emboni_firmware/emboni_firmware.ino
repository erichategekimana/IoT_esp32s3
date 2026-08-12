/*
 * emboni_firmware.ino
 * E-Mboni — AI-Powered Assistive Navigation Device
 * Main sketch: setup() + non-blocking loop() state machine
 *
 * Hardware: Seeed Studio XIAO ESP32-S3 Sense
 * IDE: Arduino IDE
 * Author: E-Mboni Project
 */

#include <Arduino.h>
#include <WiFi.h>

#include "component_rules.h"
#include "buzzer_manager.h"
#include "sensor_manager.h"
#include "camera_manager.h"
#include "mic_manager.h"
#include "voice_controller.h"
#include "firebase_manager.h"
#include "firebase_config.h"

// ─────────────────────────────────────────────────────────────────────────────
//  GLOBAL STATE
// ─────────────────────────────────────────────────────────────────────────────
static DeviceState device_state     = STATE_SLEEPING;
static DeviceState prev_state       = STATE_SLEEPING;

// millis() timers (non-blocking)
static uint32_t last_sensor_read    = 0;
static uint32_t last_camera_capture = 0;
static uint32_t last_firebase_push  = 0;
static uint32_t last_feedback_poll  = 0;

// Last sensor reading (used for capture trigger decision)
static SensorData last_sensor       = { -1, false, RISK_UNKNOWN, false };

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
//  SETUP
// ─────────────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(SERIAL_BAUD_RATE);

    // Wait up to 3s for Serial Monitor
    unsigned long t = millis();
    while (!Serial && (millis() - t < 3000));

    Serial.println("\n╔═══════════════════════════════╗");
    Serial.println("║   E-Mboni Device Starting...  ║");
    Serial.println("╚═══════════════════════════════╝");

    buzzer_init();

    // 1. Wi-Fi
    wifi_connect();

    // 2. Firebase
    if (!firebase_init()) {
        Serial.println("[BOOT] Firebase failed — continuing without cloud.");
    }

    // 3. Camera
    if (!camera_init()) {
        Serial.println("[BOOT] Camera failed — frames disabled.");
    }

    // 4. Sensors
    if (!sensor_init()) {
        Serial.println("[BOOT] Sensor init failed — distance disabled.");
    }

    // 5. Microphone + Voice controller
    if (mic_init()) {
        voice_init();
    } else {
        Serial.println("[BOOT] Mic failed — voice control disabled.");
    }

    // 6. Boot complete signal
    buzzer_ready();  // 1 short beep
    set_state(STATE_STANDBY);

    Serial.println("[BOOT] E-Mboni ready. Clap to wake.");
    Serial.println("────────────────────────────────────────");
}

// ─────────────────────────────────────────────────────────────────────────────
//  LOOP
// ─────────────────────────────────────────────────────────────────────────────
void loop() {
    uint32_t now = millis();

    // ── 1. Voice controller (always running) ─────────────────────────────────
    VoiceCommand cmd = voice_tick();

    if (cmd == VOICE_CMD_ON) {
        if (device_state != STATE_ACTIVE) {
            buzzer_active();           // 3 fast beeps
            set_state(STATE_ACTIVE);
            // Reset timers so actions fire promptly
            last_sensor_read    = 0;
            last_camera_capture = 0;
            last_firebase_push  = 0;
            last_feedback_poll  = 0;
        } else {
            buzzer_standby();          // 1 long beep
            set_state(STATE_STANDBY);
        }
    }

    // ── 2. ACTIVE state operations ───────────────────────────────────────────
    if (device_state == STATE_ACTIVE) {

        // 2a. Read sensors
        if ((now - last_sensor_read) >= SENSOR_READ_INTERVAL_MS) {
            last_sensor_read = now;
            last_sensor      = sensor_read();

            Serial.printf("[SENSOR] dist:%dmm motion:%s level:%s\n",
                          last_sensor.distance_mm,
                          last_sensor.motion_detected ? "YES" : "no",
                          risk_level_name(last_sensor.risk_level));

            // Fire buzzer based on risk
            switch (last_sensor.risk_level) {
                case RISK_CAUTION: buzzer_caution(); break;
                case RISK_WARNING: buzzer_warning(); break;
                case RISK_DANGER:  buzzer_danger();  break;
                default: break;
            }

            // Immediate capture on serious event
            if (sensor_should_capture(last_sensor)) {
                last_camera_capture = 0;  // Force capture on next camera block
            }
        }

        // 2b. Push sensor data to Firebase
        if ((now - last_firebase_push) >= FIREBASE_PUSH_INTERVAL_MS) {
            last_firebase_push = now;
            if (last_sensor.valid) {
                firebase_push_sensor(last_sensor);
            }
        }

        // 2c. Camera capture + push
        if ((now - last_camera_capture) >= CAMERA_CAPTURE_INTERVAL_MS) {
            last_camera_capture = now;
            camera_fb_t* fb = camera_capture();
            if (fb) {
                String fid = firebase_push_frame(fb);
                camera_release(fb);
                if (fid.length() > 0) {
                    Serial.printf("[CAMERA] Frame ID: %s pushed to Firebase.\n", fid.c_str());
                }
            }
        }

        // 2d. Poll Firebase feedback from AI worker
        if ((now - last_feedback_poll) >= FIREBASE_POLL_INTERVAL_MS) {
            last_feedback_poll = now;
            FeedbackData fb_data = firebase_poll_feedback();
            if (fb_data.is_new) {
                Serial.printf("[FEEDBACK] \"%s\" [%s]\n",
                              fb_data.message.c_str(), fb_data.severity.c_str());
                buzzer_feedback(fb_data.severity);
            }
        }
    }

    // ── 3. State change sync ─────────────────────────────────────────────────
    // (handled inside set_state — already pushed to Firebase)

    // ── 4. WiFi watchdog ─────────────────────────────────────────────────────
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WIFI] Disconnected — reconnecting...");
        wifi_connect();
    }
}
