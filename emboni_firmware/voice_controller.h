#ifndef VOICE_CONTROLLER_H
#define VOICE_CONTROLLER_H

#include <Arduino.h>
#include "component_rules.h"

// Initialize voice controller (mic must already be inited)
bool voice_init();

// Call every loop iteration — non-blocking.
// Returns VOICE_CMD_NONE normally, VOICE_CMD_ON or VOICE_CMD_OFF when command detected.
VoiceCommand voice_tick();

// Returns the current internal FSM state (for logging)
DeviceState voice_get_state();

#endif  // VOICE_CONTROLLER_H
