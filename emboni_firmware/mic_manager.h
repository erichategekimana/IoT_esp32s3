#ifndef MIC_MANAGER_H
#define MIC_MANAGER_H

#include <Arduino.h>
#include "component_rules.h"

bool   mic_init();

// Read up to num_samples into buffer. Returns actual samples read.
size_t mic_read(int16_t* buffer, size_t num_samples);

// Compute RMS energy of a sample buffer (used for wake detection)
uint32_t mic_rms(const int16_t* buffer, size_t num_samples);

#endif  // MIC_MANAGER_H
