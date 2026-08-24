# E-Mboni: AI-Powered Assistive Navigation Device

**E-Mboni** is an intelligent, dual-tier assistive navigation wearable designed for visually impaired individuals. It combines **zero-latency local hardware obstacle reflexes** with **rich cloud-based AI vision scene understanding and spoken audio guidance**.

---

## 🌟 Key Architecture & How It Works

```
 ┌────────────────────────────────────────────────────────────────────────┐
 │                      XIAO ESP32-S3 SENSE WEARABLE                      │
 │                                                                        │
 │  [ Core 0 : Real-Time Hardware Reflex ]                                │
 │   VL53L0X ToF Sensor ──(60ms Loop)──> Danger / Warning Thresholds     │
 │                                              │                         │
 │                                   ┌──────────┴──────────┐              │
 │                                   ▼                     ▼              │
 │                             [ Active Buzzer ]   [ Haptic Vibrator ]    │
 │                              (Instant Beeps)      (Tactile Pulses)     │
 │                                                                        │
 │  [ Core 1 : Background Cloud Pipeline ]                                │
 │   OV2640 Camera + Telemetry ──(WiFi / SSL)──> Firebase RTDB            │
 └──────────────────────────────────┬─────────────────────────────────────┘
                                    │
                                    ▼
 ┌────────────────────────────────────────────────────────────────────────┐
 │                       FIREBASE REALTIME DATABASE                       │
 │    • /emboni/camera       <-- Latest image frame (Base64)              │
 │    • /emboni/sensor_data  <-- Distance telemetry (mm) & Risk Level     │
 │    • /emboni/feedback     --> AI Spoken Advice, Severity & Audio (PCM) │
 └──────────────────────────────────┬─────────────────────────────────────┘
                                    │
                                    ▼
 ┌────────────────────────────────────────────────────────────────────────┐
 │                           PYTHON AI WORKER                             │
 │    1. Fetches new frames & distance telemetry                          │
 │    2. Analyzes scene using configured AI Provider:                     │
 │       • YOLO (Local Real-Time Object Detection)                        │
 │       • Google Gemini (Multimodal Cloud Vision)                        │
 │       • LM Studio (Local LLM / Vision)                                 │
 │    3. Synthesizes natural spoken voice audio (gTTS / 16kHz PCM)        │
 │    4. Writes guidance back to Firebase for speaker & companion web app │
 └────────────────────────────────────────────────────────────────────────┘
```

### 1. Tier 1: Real-Time Physical Reflex Engine (Local ESP32-S3)
* Runs independently on **ESP32-S3 Core 0** via FreeRTOS without waiting for network or cloud AI responses.
* Reads the VL53L0X Time-of-Flight distance sensor every **60ms (~16.6 Hz)**:
  * **Danger (`< 500mm` / 0.5m)**: High-power strong vibration + rapid buzzer alarm.
  * **Warning (`< 800mm` / 0.8m)**: 2-spike medium vibration + warning double beep.
  * **Caution (`< 1200mm` / 1.2m)**: Single caution beep (no vibration).
  * **Clear (`≥ 1200mm`)**: Safe distance.

### 2. Tier 2: Cloud AI Vision & Voice Pipeline (`ai_worker`)
* Runs on a computer, server, or edge device.
* Listens to Firebase Realtime Database for new camera frames uploaded by the device.
* Analyzes objects, obstacles, and path hazards using computer vision / multimodal AI.
* Formats spatial distance guidance, generates spoken voice audio, and syncs the response back to Firebase in real-time.

---

## 🚀 Setting Up & Running the AI Worker (`ai_worker`)

The `ai_worker` is the core intelligence backend that processes visual frames from the wearable and sends back actionable spoken guidance.

### 1. Prerequisites
* **Python 3.10+**
* A **Firebase Realtime Database** project with a Service Account Key (`serviceAccountKey.json`).

### 2. Installation
Navigate to the project root and set up a Python virtual environment:

```bash
# Create and activate virtual environment
python3 -m venv ai_worker/.venv
source ai_worker/.venv/bin/activate

# Install required dependencies
pip install -r ai_worker/requirements.txt

# (Optional) If you plan to use local YOLO detection:
pip install ultralytics
```

### 3. Firebase Service Account Setup
1. Open the [Firebase Console](https://console.firebase.google.com/).
2. Go to **Project Settings** &rarr; **Service Accounts**.
3. Click **Generate new private key** and download the JSON file.
4. Rename and place the file at:
   ```
   ai_worker/serviceAccountKey.json
   ```

### 4. Configuration (`.env`)
Create your configuration file from the template:

```bash
cp ai_worker/.env.example ai_worker/.env
```

Edit `ai_worker/.env` to configure your AI provider and keys:

```ini
# AI Provider Options: "yolo" | "gemini" | "lmstudio"
AI_PROVIDER=yolo

# Option A: Local YOLO Configuration
YOLO_MODEL=yolov8n.pt
YOLO_MODELS_DIR=/path/to/your/yolo_models

# Option B: Cloud Google Gemini Vision
GEMINI_API_KEY=your_gemini_api_key_here

# Option C: Local LM Studio Vision Server
LMSTUDIO_API_URL=http://localhost:1234/v1
```

### 5. Running the Worker
Start the AI worker process:

```bash
python3 ai_worker/worker.py
```

You will see output similar to:
```
╔══════════════════════════════════════════════════════╗
║      E-Mboni Modular AI Vision Worker Active        ║
╚══════════════════════════════════════════════════════╝
[WORKER] Initializing AI Provider (YOLO)...
[FIREBASE] Admin SDK initialized successfully.
[WORKER] Polling Firebase every 0.5s. Waiting for frames...
```

Whenever the ESP32 captures a frame, the worker will automatically detect it, analyze the obstacle with distance integration, generate TTS voice audio, and write feedback back to Firebase.

---

## 🛠️ Flashing & Updating the ESP32-S3 Firmware (`emboni_firmware`)

The firmware runs on the **Seeed Studio XIAO ESP32-S3 Sense** board.

### Hardware Pinout Reference
| Peripheral | Pin | ESP32-S3 GPIO | Description |
| :--- | :--- | :--- | :--- |
| **Speaker** | `D1` | `GPIO 2` | Transistor-driven speaker (16kHz PCM audio & chimes) |
| **Buzzer** | `D2` | `GPIO 3` | Active buzzer (+) |
| **Vibrator** | `D3` | `GPIO 4` | Transistor-driven coin vibration motor (PWM controlled) |
| **VL53L0X SDA** | `D4` | `GPIO 5` | I2C Data for Time-of-Flight distance sensor |
| **VL53L0X SCL** | `D5` | `GPIO 6` | I2C Clock for Time-of-Flight distance sensor |
| **Camera** | Expansion Board | DVP Bus | OV2640 camera on XIAO Sense expansion board |

---

### Step 1: Configure Wi-Fi & Firebase Credentials
1. In the `emboni_firmware/` directory, create `firebase_config.h` from the template:
   ```bash
   cp emboni_firmware/firebase_config.h.example emboni_firmware/firebase_config.h
   ```
2. Open `emboni_firmware/firebase_config.h` and update your Wi-Fi and Firebase credentials:
   ```cpp
   #define WIFI_SSID               "YOUR_WIFI_SSID"
   #define WIFI_PASSWORD           "YOUR_WIFI_PASSWORD"

   #define FIREBASE_API_KEY        "YOUR_FIREBASE_WEB_API_KEY"
   #define FIREBASE_DATABASE_URL   "https://YOUR_PROJECT_ID-default-rtdb.firebaseio.com"
   #define FIREBASE_PROJECT_ID     "YOUR_PROJECT_ID"
   ```

---

### Step 2: Arduino IDE Configuration
1. Install **Arduino IDE** (v2.0+ recommended).
2. Add ESP32 board support via **Boards Manager**:
   * Search for `esp32` by **Espressif Systems** and install version `2.0.14` or `3.0.x`.
3. Select board: **`XIAO_ESP32S3`** (or `Seeed Studio XIAO ESP32S3`).
4. Configure the following board settings under the **Tools** menu:
   * **PSRAM**: `OPI PSRAM` (Enabled — *Mandatory for camera and audio decoding*)
   * **Flash Size**: `8MB (64Mb)`
   * **Flash Mode**: `QIO 80MHz`
   * **Partition Scheme**: `Huge APP (3MB No OTA / 1MB SPIFFS)` or `Default 4MB with spiffs`
   * **Upload Speed**: `921600`
   * **USB CDC On Boot**: `Enabled`

---

### Step 3: Install Required Arduino Libraries
Open **Library Manager** in Arduino IDE and install:
1. **`Adafruit_VL53L0X`** (by Adafruit) — for Time-of-Flight distance ranging
2. **`Firebase ESP32 Client`** (by Mobizt) — for Realtime Database sync
3. **`ArduinoJson`** (by Benoit Blanchon, v6 or v7) — for JSON serialization

---

### Step 4: Upload Firmware
1. Connect the Seeed Studio XIAO ESP32-S3 to your computer via USB-C.
2. Select the correct **COM / Serial Port**.
3. Click **Upload**.
4. Open the **Serial Monitor** at **`115200` baud** to verify boot chimes, Wi-Fi connection, and active sensor loop.

---

## 🌐 Audio Companion Web Dashboard (Optional)

The project includes a standalone web companion located at `audio_companion/index.html`.

* Open `audio_companion/index.html` directly in any modern browser (Chrome, Edge, Safari).
* It provides a real-time visual monitor of:
  * Live camera frames received by Firebase.
  * Real-time distance sensor readings and hazard gauge.
  * Spoken audio alerts played directly via Web Speech API or Bluetooth headphones.

---

## 📁 Repository Structure

```
├── emboni_firmware/           # ESP32-S3 Arduino C++ Firmware
│   ├── emboni_firmware.ino    # Main sketch: FreeRTOS reflex task & cloud loop
│   ├── component_rules.h      # Pinout, timing & threshold constants
│   ├── sensor_manager.cpp/.h  # VL53L0X ToF sensor driver & thread-safe cache
│   ├── buzzer_manager.cpp/.h  # Active buzzer pattern engine
│   ├── vibrator_manager.cpp/.h# PWM-driven haptic vibration controller
│   ├── speaker_manager.cpp/.h # LEDC 16kHz PCM audio & chime player
│   ├── camera_manager.cpp/.h  # OV2640 camera capture driver
│   ├── firebase_manager.cpp/.h# Firebase RTDB telemetry, frame push & polling
│   └── firebase_config.h.example # Template for Wi-Fi & Firebase credentials
│
├── ai_worker/                 # Python AI Processing Pipeline
│   ├── worker.py              # Main orchestrator & Firebase listener loop
│   ├── config.py              # Configuration loader
│   ├── firebase_client.py     # Firebase Admin SDK communication
│   ├── audio_tts.py           # Text-to-speech audio & 16kHz PCM encoder
│   ├── distance_utils.py      # Natural language spatial distance formatting
│   ├── providers/             # Vision Providers (YOLO, Gemini, LM Studio)
│   ├── requirements.txt       # Python dependencies
│   └── .env.example           # AI Worker configuration template
│
└── audio_companion/           # Web-based monitoring & Bluetooth audio companion
    └── index.html             # Client dashboard
```

---

## 📄 License
This project is open source and available under the standard MIT License.
