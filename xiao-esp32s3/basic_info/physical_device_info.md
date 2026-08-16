# XIAO ESP32-S3 Physical Device & Hardware Reference Guide

This document provides physical device details, component pin mappings, camera specifications, microphone configurations, and peripheral hardware setup for the **Seeed Studio XIAO ESP32-S3 (Sense)** board based on testing and current project configurations.

---

## 1. Board Overview & Core Architecture

* **Board Model**: Seeed Studio XIAO ESP32S3 (Sense Expansion Board)
* **MCU**: Espressif ESP32-S3 (Xtensa® 32-bit LX7 dual-core processor, up to 240 MHz)
* **Flash Memory**: 8 MB Flash
* **PSRAM**: 8 MB Octal PSRAM (External PSRAM enabled & verified in `CameraWebServer.ino`)
* **Wireless Connectivity**: 2.4 GHz Wi-Fi (802.11 b/g/n) & Bluetooth 5.0 (BLE)
* **Flash Partition Scheme** (from `partitions.csv`):
  * `nvs`: `0x5000` (20 KB) @ `0x9000`
  * `otadata`: `0x2000` (8 KB) @ `0xe000`
  * `app0` (Application): `0x3c0000` (3.75 MB) @ `0x10000`
  * `fr` (Face Recognition Data): `0x20000` (128 KB) @ `0x3d0000`
  * `coredump`: `0x10000` (64 KB) @ `0x3f0000`

---

## 2. Component Pins & Connected Hardware Mapping

### Expansion Header & Connected Components (from `connected_components.c`)

| Component | Function / Signal | Board Pin | ESP32-S3 GPIO | Pin Mode | Description |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Transistor Speaker** | Audio / Voice Speech (PWM) | `D1` | `GPIO 2` | `OUTPUT` | 64kHz LEDC PWM Audio + Musical Chimes |
| **Active Buzzer** | Audio Alert (+) | `D2` | `GPIO 3` | `OUTPUT` | Fast audible warning and hazard beeps |
| **Vibration Motor** | Tactile / Haptic Feedback | `D3` | `GPIO 4` | `OUTPUT` | Transistor-driven tactile vibration pulses |
| **VL53L0X Time-of-Flight** | I2C Serial Data (SDA) | `D4` | `GPIO 5` | `I2C` | High-speed I2C Data for distance measurement |
| **VL53L0X Time-of-Flight** | I2C Serial Clock (SCL) | `D5` | `GPIO 6` | `I2C` | High-speed I2C Clock for distance measurement |

### Full XIAO ESP32-S3 Pinout Reference

| Header Pin | ESP32-S3 GPIO | Default Alternate Functions | Project Usage |
| :--- | :--- | :--- | :--- |
| `D0` | GPIO 1 | ADC1_CH0 / PWM | General IO / Analog |
| `D1` | GPIO 2 | ADC1_CH1 / PWM | **Speaker (LEDC PWM Audio / Speech)** |
| `D2` | GPIO 3 | ADC1_CH2 / PWM | **Active Buzzer** |
| `D3` | GPIO 4 | ADC1_CH3 / PWM | **Vibration Motor (Haptic Alert)** |
| `D4` | GPIO 5 | ADC1_CH4 / I2C SDA | **VL53L0X Distance Sensor (SDA)** |
| `D5` | GPIO 6 | ADC1_CH5 / I2C SCL | **VL53L0X Distance Sensor (SCL)** |
| `D6` | GPIO 43 | UART TX (Serial) | Serial Communication / Debug |
| `D7` | GPIO 44 | UART RX (Serial) | Serial Communication / Debug |
| `D8` | GPIO 7 | SPI SCK / ADC | General IO / SPI |
| `D9` | GPIO 8 | SPI MISO / ADC | General IO / SPI |
| `D10` | GPIO 9 | SPI MOSI / ADC | General IO / SPI |

---

## 3. Camera Subsystem Access & Pin Configuration

The camera on the XIAO ESP32-S3 Sense is mounted via a dedicated ribbon connector on the expansion board (supports OV2640, OV3660, OV5640 sensors).

### Camera Pin Mapping (`CAMERA_MODEL_XIAO_ESP32S3` from `camera_pins.h`)

| Signal Name | ESP32-S3 GPIO | Description |
| :--- | :--- | :--- |
| `XCLK` | `GPIO 10` | Master System Clock (20 MHz) |
| `PCLK` | `GPIO 13` | Pixel Clock |
| `VSYNC` | `GPIO 38` | Vertical Sync |
| `HREF` | `GPIO 47` | Horizontal Reference |
| `SIOD` (SDA) | `GPIO 40` | SCCB Data (I2C) |
| `SIOC` (SCL) | `GPIO 39` | SCCB Clock (I2C) |
| `Y9` | `GPIO 48` | Camera Data Bit 7 |
| `Y8` | `GPIO 11` | Camera Data Bit 6 |
| `Y7` | `GPIO 12` | Camera Data Bit 5 |
| `Y6` | `GPIO 14` | Camera Data Bit 4 |
| `Y5` | `GPIO 16` | Camera Data Bit 3 |
| `Y4` | `GPIO 18` | Camera Data Bit 2 |
| `Y3` | `GPIO 17` | Camera Data Bit 1 |
| `Y2` | `GPIO 15` | Camera Data Bit 0 |
| `PWDN` | `-1` | Power Down (Not used) |
| `RESET` | `-1` | Hardware Reset (Software managed) |

### How to Access the Camera in Code

1. **Initialization (`esp_camera.h`)**:
   ```cpp
   #include "esp_camera.h"

   camera_config_t config;
   config.ledc_channel = LEDC_CHANNEL_0;
   config.ledc_timer   = LEDC_TIMER_0;
   config.pin_d0       = Y2_GPIO_NUM; // GPIO 15
   config.pin_d1       = Y3_GPIO_NUM; // GPIO 17
   config.pin_d2       = Y4_GPIO_NUM; // GPIO 18
   config.pin_d3       = Y5_GPIO_NUM; // GPIO 16
   config.pin_d4       = Y6_GPIO_NUM; // GPIO 14
   config.pin_d5       = Y7_GPIO_NUM; // GPIO 12
   config.pin_d6       = Y8_GPIO_NUM; // GPIO 11
   config.pin_d7       = Y9_GPIO_NUM; // GPIO 48
   config.pin_xclk     = XCLK_GPIO_NUM; // GPIO 10
   config.pin_pclk     = PCLK_GPIO_NUM; // GPIO 13
   config.pin_vsync    = VSYNC_GPIO_NUM; // GPIO 38
   config.pin_href     = HREF_GPIO_NUM;  // GPIO 47
   config.pin_sccb_sda = SIOD_GPIO_NUM;  // GPIO 40
   config.pin_sccb_scl = SIOC_GPIO_NUM;  // GPIO 39
   config.pin_pwdn     = PWDN_GPIO_NUM;  // -1
   config.pin_reset    = RESET_GPIO_NUM; // -1
   config.xclk_freq_hz = 20000000;
   config.pixel_format = PIXFORMAT_JPEG;
   config.frame_size   = FRAMESIZE_UXGA;
   config.fb_location  = CAMERA_FB_IN_PSRAM;
   config.jpeg_quality = 10;
   config.fb_count     = 2;
   config.grab_mode    = CAMERA_GRAB_LATEST;

   esp_err_t err = esp_camera_init(&config);
   ```

2. **Frame Capture & Buffer Release**:
   ```cpp
   camera_fb_t * fb = esp_camera_fb_get();
   if (!fb) {
       Serial.println("Camera capture failed!");
       return;
   }
   // Process fb->buf (buffer size: fb->len, width: fb->width, height: fb->height)
   esp_camera_fb_return(fb); // Mandatory to prevent buffer memory leak
   ```

3. **HTTP Web Server Controls & Streaming Endpoints** (as tested in `app_httpd.cpp`):
   * `http://<ESP32_IP>/capture` : Captures and downloads a single image snapshot.
   * `http://<ESP32_IP>/stream`  : Serves a continuous MJPEG video stream.
   * `http://<ESP32_IP>/status`  : Returns JSON detailing active camera sensor settings.
   * `http://<ESP32_IP>/control` : Accepts query parameters (e.g. `?var=framesize&val=5`) to change frame size, quality, contrast, etc.

---

## 4. Microphone Subsystem Access & Configuration

The Seeed Studio XIAO ESP32-S3 Sense expansion board features an onboard **MSM261S4030H0 Digital PDM Microphone**.

### Microphone Pin Allocation

| Signal Name | ESP32-S3 GPIO | Description |
| :--- | :--- | :--- |
| `PDM CLK` (I2S Clock) | `GPIO 42` | Clock signal generated by ESP32-S3 I2S controller |
| `PDM DIN` (I2S Data Input) | `GPIO 41` | Digital audio stream from microphone |

### How to Access the Microphone in Code

The digital PDM microphone is accessed via the ESP32-S3 **I2S (Inter-IC Sound) Peripheral** configured in **PDM Receive (RX) Mode**.

```cpp
#include "driver/i2s.h"

#define I2S_SD      41  // PDM DIN
#define I2S_WS      42  // PDM CLK
#define I2S_PORT    I2S_NUM_0
#define SAMPLE_RATE 16000

void setupMicrophone() {
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM),
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 64,
        .use_apll = false
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_PIN_NO_CHANGE,
        .ws_io_num = I2S_WS,     // GPIO 42
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = I2S_SD    // GPIO 41
    };

    i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
    i2s_set_pin(I2S_PORT, &pin_config);
}

void readAudioSample(int16_t *buffer, size_t buffer_size) {
    size_t bytes_read = 0;
    i2s_read(I2S_PORT, buffer, buffer_size, &bytes_read, portMAX_DELAY);
}
```

---

## 5. MicroSD Card & Power Management

* **MicroSD Card Interface**: Integrated on the Sense expansion board. Operates over SDMMC / SPI mode.
  * SD Clock: `GPIO 21`
  * SD Command / CS: `GPIO 38`
  * SD Data 0: `GPIO 47`
* **Power Management**:
  * Operating Voltage: 3.3V Logic.
  * Power Supply: 5V via USB Type-C port or `5V`/`GND` header pins.
  * Integrated LiPo Battery Charger IC for portable deployment.
