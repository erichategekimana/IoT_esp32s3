#ifndef FIREBASE_MANAGER_H
#define FIREBASE_MANAGER_H

#include <Arduino.h>
#include "sensor_manager.h"
#include "esp_camera.h"

struct FeedbackData {
    String  message;      // e.g. "Person ahead."
    String  severity;     // "low" | "medium" | "high"
    String  frame_id;     // frame this feedback corresponds to
    bool    audio_ready;  // true if speech audio payload is available
    bool    is_new;       // true if this is fresher than last seen
};

bool         firebase_init();
void         firebase_push_sensor(const SensorData& data);
String       firebase_push_frame(camera_fb_t* fb, int distance_mm = -1);   // Returns frame_id or ""
void         firebase_push_device_state(const char* state);
FeedbackData firebase_poll_feedback();

// Fetches 8-bit PCM audio from /emboni/feedback/audio/pcm_b64 using dedicated SSL buffer.
// Caller is responsible for calling free(pcm_buf) after playback.
uint8_t*     firebase_fetch_audio(size_t* out_len);

// Internal — generates a simple unique frame ID from millis
String       firebase_make_frame_id();

#endif  // FIREBASE_MANAGER_H

