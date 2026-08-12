#include "firebase_manager.h"
#include <FirebaseESP32.h>
#include <ArduinoJson.h>
#include "firebase_config.h"
#include "mbedtls/base64.h"

// ─────────────────────────────────────────────────────────────────────────────
//  FirebaseESP32 objects (Mobizt library)
// ─────────────────────────────────────────────────────────────────────────────
static FirebaseData   fbdo;
static FirebaseConfig fb_config;
static FirebaseAuth   fb_auth;

// Track last seen feedback timestamp to detect new entries
static String _last_feedback_ts = "";

// ─────────────────────────────────────────────────────────────────────────────
bool firebase_init() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[FIREBASE] Error: WiFi is not connected!");
        return false;
    }

    // Clean URL: FirebaseESP32 library requires plain host (without "https://" or trailing "/")
    static String clean_url = FIREBASE_DATABASE_URL;
    clean_url.replace("https://", "");
    clean_url.replace("http://", "");
    while (clean_url.endsWith("/")) {
        clean_url.remove(clean_url.length() - 1);
    }

    fb_config.api_key      = FIREBASE_API_KEY;
    fb_config.database_url = clean_url.c_str();

    Serial.println("[FIREBASE] Initializing...");
    Serial.printf("[FIREBASE] DB Host: %s\n", clean_url.c_str());

#if defined(FIREBASE_USER_EMAIL) && defined(FIREBASE_USER_PASSWORD)
    Serial.println("[FIREBASE] Using Email/Password Auth");
    fb_auth.user.email    = FIREBASE_USER_EMAIL;
    fb_auth.user.password = FIREBASE_USER_PASSWORD;
#else
    Serial.println("[FIREBASE] Attempting Anonymous Authentication...");
    if (!Firebase.signUp(&fb_config, &fb_auth, "", "")) {
        Serial.printf("[FIREBASE] Anonymous signUp info: %s\n",
                      fb_config.signer.tokens.error.message.c_str());
        Serial.println("[FIREBASE] Enabling Test Mode (Public RTDB Access)...");
        fb_config.signer.test_mode = true;
    } else {
        Serial.println("[FIREBASE] Anonymous Sign-Up Success!");
    }
#endif

    Firebase.begin(&fb_config, &fb_auth);
    Firebase.reconnectWiFi(true);

    // Increase BearSSL SSL buffer & payload limits for base64 camera frame payloads
    fbdo.setBSSLBufferSize(8192, 8192);
    fbdo.setResponseSize(16384);

    Serial.print("[FIREBASE] Connecting to Realtime Database");
    unsigned long t0 = millis();
    while (!Firebase.ready() && (millis() - t0) < 10000) {
        Serial.print(".");
        delay(500);
    }
    Serial.println();

    if (!Firebase.ready()) {
        Serial.printf("[FIREBASE] Connection FAILED — error: %s\n", fbdo.errorReason().c_str());
        return false;
    }

    // Perform a LIVE test write to confirm active communication with Firebase RTDB
    if (Firebase.setString(fbdo, "/emboni/device/status", "online")) {
        Serial.println("[FIREBASE] REAL CONNECTIVITY CONFIRMED! (Live Write Succeeded)");
    } else {
        Serial.printf("[FIREBASE] Connection WARNING — Write Test Failed: %s\n", fbdo.errorReason().c_str());
        return false;
    }

    Serial.println("[FIREBASE] Connected to Realtime Database.");
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
void firebase_push_sensor(const SensorData& data) {
    if (!Firebase.ready()) return;

    FirebaseJson json;
    json.set("distance_mm",      data.distance_mm);
    json.set("motion_detected",  data.motion_detected);
    json.set("alert_level",      risk_level_name(data.risk_level));
    json.set("timestamp",        (int)(millis() / 1000));

    if (Firebase.setJSON(fbdo, "/emboni/sensor_data", json)) {
        Serial.printf("[FIREBASE] Sensor pushed — dist:%dmm motion:%s level:%s\n",
                      data.distance_mm,
                      data.motion_detected ? "YES" : "no",
                      risk_level_name(data.risk_level));
    } else {
        Serial.printf("[FIREBASE] Sensor push FAILED: %s\n", fbdo.errorReason().c_str());
    }
}

// ─────────────────────────────────────────────────────────────────────────────
String firebase_make_frame_id() {
    return "f" + String(millis());
}

// ─────────────────────────────────────────────────────────────────────────────
//  Push camera frame to Firebase.
//
//  Strategy: JPEG bytes are base64-encoded and stored in RTDB under
//  /emboni/camera/latest_frame_b64. The Python AI worker reads this field,
//  decodes, and processes. Frame metadata (ID + timestamp) is stored separately
//  so the worker can detect new frames by watching /emboni/camera/frame_id.
//
//  NOTE: At QVGA quality=12, frames are ~10–20 KB → base64 is ~15–27 KB.
//  This is well within RTDB's per-node limit.
// ─────────────────────────────────────────────────────────────────────────────
String firebase_push_frame(camera_fb_t* fb, int distance_mm) {
    if (!Firebase.ready() || !fb) return "";

    String frame_id = firebase_make_frame_id();

    // ── Base64 encode ──────────────────────────────────────────────────────
    // Arduino's built-in base64 encoder
    size_t b64_len = (fb->len + 2) / 3 * 4 + 1;
    char*  b64_buf = (char*)malloc(b64_len);
    if (!b64_buf) {
        Serial.println("[FIREBASE] Frame push FAILED: malloc error.");
        return "";
    }

    // Use mbedtls base64 (available in Arduino ESP32 core via mbedtls/base64.h)
    size_t out_len = 0;
    mbedtls_base64_encode((unsigned char*)b64_buf, b64_len, &out_len,
                           fb->buf, fb->len);
    b64_buf[out_len] = '\0';

    // ── Write frame data ───────────────────────────────────────────────────
    FirebaseJson meta;
    meta.set("frame_id",         frame_id);
    meta.set("timestamp",        (int)(millis() / 1000));
    meta.set("size_bytes",       (int)fb->len);
    meta.set("distance_mm",      distance_mm);
    meta.set("latest_frame_b64", String(b64_buf));

    free(b64_buf);

    if (Firebase.setJSON(fbdo, "/emboni/camera", meta)) {
        Serial.printf("[FIREBASE] Frame pushed — ID:%s (%zu bytes, dist:%dmm)\n", frame_id.c_str(), fb->len, distance_mm);
        return frame_id;
    } else {
        Serial.printf("[FIREBASE] Frame push FAILED: %s\n", fbdo.errorReason().c_str());
        return "";
    }
}

// ─────────────────────────────────────────────────────────────────────────────
void firebase_push_device_state(const char* state) {
    if (!Firebase.ready()) return;

    FirebaseJson json;
    json.set("status",    state);
    json.set("last_seen", (int)(millis() / 1000));
    json.set("wifi_rssi", (int)WiFi.RSSI());

    Firebase.setJSON(fbdo, "/emboni/device", json);
    Serial.printf("[FIREBASE] Device state: %s\n", state);
}

// ─────────────────────────────────────────────────────────────────────────────
FeedbackData firebase_poll_feedback() {
    FeedbackData result = { "", "", "", false };
    if (!Firebase.ready()) return result;

    if (!Firebase.getJSON(fbdo, "/emboni/feedback/latest")) {
        // No feedback yet — not an error
        return result;
    }

    FirebaseJson    json;
    FirebaseJsonData jd;
    json.setJsonData(fbdo.jsonString());

    json.get(jd, "message");  if (jd.success) result.message  = jd.stringValue;
    json.get(jd, "severity"); if (jd.success) result.severity = jd.stringValue;
    json.get(jd, "frame_id"); if (jd.success) result.frame_id = jd.stringValue;
    json.get(jd, "timestamp");
    String ts = jd.success ? jd.stringValue : "";

    if (ts != _last_feedback_ts && result.message.length() > 0) {
        result.is_new      = true;
        _last_feedback_ts  = ts;
        Serial.printf("[FIREBASE] New feedback: \"%s\" [%s]\n",
                      result.message.c_str(), result.severity.c_str());
    }

    return result;
}
