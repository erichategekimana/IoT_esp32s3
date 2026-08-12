#ifndef CAMERA_MANAGER_H
#define CAMERA_MANAGER_H

#include <Arduino.h>
#include "esp_camera.h"

bool          camera_init();
camera_fb_t*  camera_capture();
void          camera_release(camera_fb_t* fb);

#endif  // CAMERA_MANAGER_H
