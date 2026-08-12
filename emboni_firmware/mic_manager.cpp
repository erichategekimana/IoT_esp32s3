#include "mic_manager.h"
#include "driver/i2s.h"
#include <math.h>

#define I2S_PORT I2S_NUM_0

bool mic_init() {
    i2s_config_t i2s_config = {
        .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM),
        .sample_rate          = MIC_SAMPLE_RATE,
        .bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count        = MIC_DMA_BUF_COUNT,
        .dma_buf_len          = MIC_DMA_BUF_LEN,
        .use_apll             = false
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num   = I2S_PIN_NO_CHANGE,
        .ws_io_num    = MIC_PDM_CLK_PIN,   // GPIO 42
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num  = MIC_PDM_DIN_PIN    // GPIO 41
    };

    esp_err_t err = i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
    if (err != ESP_OK) {
        Serial.printf("[MIC] Driver install FAILED: 0x%x\n", err);
        return false;
    }

    err = i2s_set_pin(I2S_PORT, &pin_config);
    if (err != ESP_OK) {
        Serial.printf("[MIC] Pin config FAILED: 0x%x\n", err);
        return false;
    }

    Serial.println("[MIC] PDM microphone ready (GPIO41=DIN, GPIO42=CLK).");
    return true;
}

size_t mic_read(int16_t* buffer, size_t num_samples) {
    size_t bytes_read = 0;
    // Timeout 100ms — non-hanging
    i2s_read(I2S_PORT, buffer, num_samples * sizeof(int16_t), &bytes_read, pdMS_TO_TICKS(100));
    return bytes_read / sizeof(int16_t);
}

uint32_t mic_rms(const int16_t* buffer, size_t num_samples) {
    if (num_samples == 0) return 0;

    // 1. Calculate DC mean (average DC level)
    int64_t sum = 0;
    for (size_t i = 0; i < num_samples; i++) {
        sum += buffer[i];
    }
    int32_t mean = (int32_t)(sum / (int64_t)num_samples);

    // 2. Calculate AC variance (sound energy with DC offset removed)
    int64_t sum_sq = 0;
    for (size_t i = 0; i < num_samples; i++) {
        int32_t dev = (int32_t)buffer[i] - mean;
        sum_sq += dev * dev;
    }

    return (uint32_t)sqrt((double)(sum_sq / (int64_t)num_samples));
}
