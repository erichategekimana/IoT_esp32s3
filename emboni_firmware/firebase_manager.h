#ifndef FIREBASE_MANAGER_H
#define FIREBASE_MANAGER_H

#include <Arduino.h>
#include "sensor_manager.h"
#include "esp_camera.h"

struct FeedbackData {
    String  message;    // e.g. "Person ahead."
    String  severity;   // "low" | "medium" | "high"
    String  frame_id;   // frame this feedback corresponds to
    bool    is_new;     // true if this is fresher than last seen
};

bool         firebase_init();
void         firebase_push_sensor(const SensorData& data);
String       firebase_push_frame(camera_fb_t* fb, int distance_mm = -1);   // Returns frame_id or ""
void         firebase_push_device_state(const char* state);
FeedbackData firebase_poll_feedback();

// Internal — generates a simple unique frame ID from millis
String       firebase_make_frame_id();

#endif  // FIREBASE_MANAGER_H
