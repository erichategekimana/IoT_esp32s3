#include "firebase_manager.h"
#include <FirebaseESP32.h>
#include <ArduinoJson.h>
#include "firebase_config.h"
#include "mbedtls/base64.h"

// ─────────────────────────────────────────────────────────────────────────────
//  FirebaseESP32 objects (Mobizt library)
//  Dedicated handles for push operations, feedback polling, and audio fetches
//  to prevent SSL socket collisions and buffer overflow errors.
// ─────────────────────────────────────────────────────────────────────────────
static FirebaseData   fbdo_push;
static FirebaseData   fbdo_poll;
static FirebaseData   fbdo_audio;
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

    // Configure BearSSL SSL buffers:
    // 1. fbdo_push: 16384 bytes RX to fit maximum standard TLS 1.2/1.3 record fragments
    fbdo_push.setBSSLBufferSize(16384, 4096);
    fbdo_push.setResponseSize(16384);

    // 2. fbdo_poll: Dedicated lightweight handle for polling feedback metadata (~150 bytes)
    fbdo_poll.setBSSLBufferSize(4096, 512);
    fbdo_poll.setResponseSize(4096);

    // 3. fbdo_audio: Dedicated large handle in PSRAM for fetching 8-bit PCM audio (~10-25KB)
    fbdo_audio.setBSSLBufferSize(32768, 4096);
    fbdo_audio.setResponseSize(32768);

    Serial.print("[FIREBASE] Connecting to Realtime Database");
    unsigned long t0 = millis();
    while (!Firebase.ready() && (millis() - t0) < 10000) {
        Serial.print(".");
        delay(500);
    }
    Serial.println();

    if (!Firebase.ready()) {
        Serial.printf("[FIREBASE] Connection FAILED — error: %s\n", fbdo_push.errorReason().c_str());
        return false;
    }

    // Perform a LIVE test write to confirm active communication with Firebase RTDB
    if (Firebase.setString(fbdo_push, "/emboni/device/status", "online")) {
        Serial.println("[FIREBASE] REAL CONNECTIVITY CONFIRMED! (Live Write Succeeded)");
    } else {
        Serial.printf("[FIREBASE] Connection WARNING — Write Test Failed: %s\n", fbdo_push.errorReason().c_str());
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
    json.set("alert_level",      risk_level_name(data.risk_level));
    json.set("timestamp",        (int)(millis() / 1000));

    if (Firebase.setJSON(fbdo_push, "/emboni/sensor_data", json)) {
        Serial.printf("[FIREBASE] Sensor pushed — dist:%dmm level:%s\n",
                      data.distance_mm,
                      risk_level_name(data.risk_level));
    } else {
        Serial.printf("[FIREBASE] Sensor push FAILED: %s\n", fbdo_push.errorReason().c_str());
    }
}

// ─────────────────────────────────────────────────────────────────────────────
String firebase_make_frame_id() {
    return "f" + String(millis());
}

// ─────────────────────────────────────────────────────────────────────────────
//  Push camera frame to Firebase.
// ─────────────────────────────────────────────────────────────────────────────
String firebase_push_frame(camera_fb_t* fb, int distance_mm) {
    if (!Firebase.ready() || !fb) return "";

    String frame_id = firebase_make_frame_id();

    // ── Base64 encode ──────────────────────────────────────────────────────
    size_t b64_len = (fb->len + 2) / 3 * 4 + 1;
    char*  b64_buf = (char*)malloc(b64_len);
    if (!b64_buf) {
        Serial.println("[FIREBASE] Frame push FAILED: malloc error.");
        return "";
    }

    // Use mbedtls base64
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

    if (Firebase.setJSON(fbdo_push, "/emboni/camera", meta)) {
        Serial.printf("[FIREBASE] Frame pushed — ID:%s (%zu bytes, dist:%dmm)\n", frame_id.c_str(), fb->len, distance_mm);
        return frame_id;
    } else {
        Serial.printf("[FIREBASE] Frame push FAILED: %s\n", fbdo_push.errorReason().c_str());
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

    Firebase.setJSON(fbdo_push, "/emboni/device", json);
    Serial.printf("[FIREBASE] Device state: %s\n", state);
}

// ─────────────────────────────────────────────────────────────────────────────
FeedbackData firebase_poll_feedback() {
    FeedbackData result = { "", "", "", false, false };
    if (!Firebase.ready()) return result;

    if (!Firebase.getJSON(fbdo_poll, "/emboni/feedback/latest")) {
        // No feedback yet or network glitch — not a fatal error
        return result;
    }

    FirebaseJson    json;
    FirebaseJsonData jd;
    json.setJsonData(fbdo_poll.jsonString());

    json.get(jd, "message");     if (jd.success) result.message     = jd.stringValue;
    json.get(jd, "severity");    if (jd.success) result.severity    = jd.stringValue;
    json.get(jd, "frame_id");    if (jd.success) result.frame_id    = jd.stringValue;
    json.get(jd, "audio_ready"); if (jd.success) result.audio_ready = jd.boolValue;
    json.get(jd, "timestamp");
    String ts = jd.success ? jd.stringValue : "";

    if (ts != _last_feedback_ts && result.message.length() > 0) {
        result.is_new      = true;
        _last_feedback_ts  = ts;
        Serial.printf("[FIREBASE] New feedback: \"%s\" [%s] (Audio ready: %s)\n",
                      result.message.c_str(), result.severity.c_str(),
                      result.audio_ready ? "YES" : "no");
    }

    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Fetch 8-bit PCM audio from /emboni/feedback/audio/pcm_b64.
//  Allocates decoded PCM byte array in PSRAM. Caller must call free() after use.
// ─────────────────────────────────────────────────────────────────────────────
uint8_t* firebase_fetch_audio(size_t* out_len) {
    if (out_len) *out_len = 0;
    if (!Firebase.ready()) return nullptr;

    Serial.println("[FIREBASE] Fetching speech audio payload...");
    if (!Firebase.getString(fbdo_audio, "/emboni/feedback/audio/pcm_b64")) {
        Serial.printf("[FIREBASE] Audio fetch FAILED: %s\n", fbdo_audio.errorReason().c_str());
        return nullptr;
    }

    String b64 = fbdo_audio.stringData();
    if (b64.length() == 0) {
        Serial.println("[FIREBASE] Audio payload was empty.");
        return nullptr;
    }

    size_t max_pcm_len = (b64.length() * 3) / 4 + 4;
    uint8_t* pcm_buf = nullptr;

    if (psramFound()) {
        pcm_buf = (uint8_t*)ps_malloc(max_pcm_len);
    }
    if (!pcm_buf) {
        pcm_buf = (uint8_t*)malloc(max_pcm_len);
    }

    if (!pcm_buf) {
        Serial.println("[FIREBASE] Audio decode FAILED: out of memory.");
        return nullptr;
    }

    size_t decoded_len = 0;
    int err = mbedtls_base64_decode(
        pcm_buf, max_pcm_len, &decoded_len,
        (const unsigned char*)b64.c_str(), b64.length()
    );

    if (err != 0 || decoded_len == 0) {
        Serial.printf("[FIREBASE] Base64 audio decode error: %d\n", err);
        free(pcm_buf);
        return nullptr;
    }

    if (out_len) *out_len = decoded_len;
    Serial.printf("[FIREBASE] Audio payload ready: %zu PCM samples (%0.2fs speech).\n",
                  decoded_len, (float)decoded_len / SPEAKER_SAMPLE_RATE);
    return pcm_buf;
}

