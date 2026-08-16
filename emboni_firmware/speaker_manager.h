#ifndef SPEAKER_MANAGER_H
#define SPEAKER_MANAGER_H

#include <Arduino.h>
#include "component_rules.h"

void speaker_init();
void speaker_tone(uint32_t freq_hz, uint32_t duration_ms);
void speaker_no_tone();

// Musical Chimes
void speaker_boot_chime();    // C5 -> E5 -> G5
void speaker_ready_chime();   // 2 pleasant melodic pings
void speaker_alert_tone();    // Short warning beep

// Voice Speech Playback (8-bit Unsigned Mono PCM)
void speaker_play_pcm(const uint8_t* pcm_data, size_t length, uint32_t sample_rate = SPEAKER_SAMPLE_RATE);
void speaker_stop();

#endif // SPEAKER_MANAGER_H
