# E-Mboni: AI-Powered Assistive Navigation System

**E-Mboni** is an assistive navigation system for visually impaired individuals. It combines a **real-time physical obstacle reflex engine** on a wearable ESP32-S3 with a **Python AI Vision Worker** that analyzes scene context, obstacles, and navigation hazards in real time.

---

## How to Set Up and Run the AI Worker (`ai_worker`)

The `ai_worker` is the core intelligence service. It continuously listens to Firebase Realtime Database for camera frames captured by the wearable device, performs vision and object recognition using your selected AI model (YOLO, Gemini, or LM Studio), generates natural spoken audio advice, and writes the response back to Firebase for playback on the wearable speaker and web companion.

Follow these step-by-step instructions to get the AI Worker running:

---

### Step 1: Prerequisites & System Requirements
Ensure you have the following installed on your machine:
* **Python 3.10+** (Check with `python3 --version`)
* **Git**

Firebase account: 
* **Firebase Project** with a Realtime Database enabled

---

### Step 2: Set Up Python Virtual Environment
Open a terminal in the root directory of this repository and create an isolated virtual environment:

```bash
# Navigate to project root (if not already there)
cd /path/to/IoT_esp32s3

# Create virtual environment in ai_worker directory
python3 -m venv ai_worker/.venv

# Activate the virtual environment
# On Linux / macOS:
source ai_worker/.venv/bin/activate
# On Windows (PowerShell):
# .\ai_worker\.venv\Scripts\Activate.ps1
```

---

### Step 3: Install Required Dependencies and other packages
Install the required Python packages into your virtual environment:

```bash
pip install --upgrade pip
pip install -r ai_worker/requirements.txt
```

*NB:* If you plan to run local **YOLO** object detection on your machine, also install `ultralytics`:
```bash
pip install ultralytics
```

---

### Step 4: Add Firebase Service Account Key (`serviceAccountKey.json`)
The AI worker uses the **Firebase Admin SDK** to read camera frames and write spoken feedback. You need to obtain a service account key from your Firebase console:

1. Open the [Firebase Console](https://console.firebase.google.com/).
2. Select your Firebase project.
3. Click the **Settings icon** in the top-left &rarr; **Project settings**.
4. Navigate to the **Service accounts** tab.
5. Click **Generate new private key** and confirm by clicking **Generate key**.
6. A `.json` file will download to your computer.
7. Rename this downloaded file to **`serviceAccountKey.json`** and move it into the `ai_worker/` directory:
   ```
   ai_worker/serviceAccountKey.json
   ```

> **Security Note:** Never commit `serviceAccountKey.json` to public Git repositories. It is already included in `.gitignore`.

---

### Step 5: Configure Environment Variables (`.env`)
Create your local environment configuration by copying the example file:

```bash
cp ai_worker/.env.example ai_worker/.env
```

Open `ai_worker/.env` in any text editor and configure your settings:

```ini
# =============================================================================
# AI PROVIDER SELECTION
# Choose one of: "yolo" | "gemini" | "lmstudio"
# =============================================================================
AI_PROVIDER=yolo

# =============================================================================
# OPTION A: Local YOLO Object Detection Settings (if AI_PROVIDER=yolo)
# =============================================================================
# Model name (e.g. yolov8n.pt, yolov8s.pt, yolov8m.pt, yolo26n.pt, rtdetr-x.pt)
YOLO_MODEL=yolov8n.pt
# Directory where your .pt weights are stored (default downloads automatically if not found)
YOLO_MODELS_DIR=/home/eric/yolo_local

# =============================================================================
# OPTION B: Cloud Google Gemini Vision Settings (if AI_PROVIDER=gemini)
# =============================================================================
# Get your API key from https://aistudio.google.com/
GEMINI_API_KEY=your_gemini_api_key_here

# =============================================================================
# OPTION C: Local LM Studio Vision Server Settings (if AI_PROVIDER=lmstudio)
# =============================================================================
# Local OpenAI-compatible server URL exposed by LM Studio
LMSTUDIO_API_URL=http://localhost:1234/v1

# =============================================================================
# FIREBASE & POLLING SETTINGS (Optional Overrides)
# =============================================================================
FIREBASE_DATABASE_URL=https://esp32s3-a8768-default-rtdb.firebaseio.com
POLL_INTERVAL_SECONDS=0.5
```

---

### Step 6: Start the AI Worker
With your virtual environment activated, run:

```bash
python3 ai_worker/worker.py
```

You should see startup logs confirming the active provider and database connection:

```
╔══════════════════════════════════════════════════════╗
║      E-Mboni Modular AI Vision Worker Active        ║
╚══════════════════════════════════════════════════════╝
[WORKER] Initializing AI Provider (YOLO)...
[FIREBASE] Admin SDK initialized successfully.
[WORKER] Polling Firebase every 0.5s. Waiting for frames...
```

---

### Step 7: How the AI Worker Operates (Under the Hood)
When running, `ai_worker` performs the following automated cycle every 0.5s:
1. **Frame Detection**: Watches `/emboni/camera` on Firebase RTDB for newly uploaded Base64 JPEG frames from the ESP32-S3.
2. **Telemetry Fusion**: Extracts real-time distance measurements (in millimeters) from the hardware ToF sensor associated with that frame.
3. **AI Scene Analysis**:
   * **YOLO**: Detects people, vehicles, obstacles, and hazards with bounding boxes and calculates spatial danger.
   * **Gemini / LM Studio**: Analyzes the image visually and outputs concise navigation instructions (e.g. *"Person approaching at 1.2 meters on the left. Step right."*).
4. **Natural Speech & Audio Bundle Generation**:
   * Uses **gTTS** to generate an MP3 audio file.
   * Encodes audio into **8kHz / 16kHz raw 8-bit unsigned PCM** formatted specifically for the transistor speaker on the ESP32-S3.
5. **Firebase Response Dispatch**: Writes the message, severity level (`"low"`, `"medium"`, `"high"`), MP3 audio, and PCM payload back to `/emboni/feedback/latest`.

---

## Overall System Architecture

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
 │    2. Analyzes scene using configured AI Provider (YOLO/Gemini/LM)     │
 │    3. Synthesizes natural spoken voice audio (gTTS / 16kHz PCM)        │
 │    4. Writes guidance back to Firebase for speaker & companion web app │
 └────────────────────────────────────────────────────────────────────────┘
```

### Dual-Tier Navigation Architecture
1. **Tier 1: Instant Physical Reflex (Local Hardware Engine)**
   * Runs locally on **ESP32-S3 Core 0** with zero network dependency.
   * Measures distance every **60ms** and reacts instantly (< 50ms):
     * **Danger (`< 500mm`)**: High-power strong vibration + rapid buzzer alarm.
     * **Warning (`< 800mm`)**: 2-spike medium vibration + warning double beep.
     * **Caution (`< 1200mm`)**: Single caution beep (no vibration).
     * **Clear (`≥ 1200mm`)**: Safe distance.
2. **Tier 2: Cloud AI Vision & Spoken Guidance (AI Worker Pipeline)**
   * Identifies what the obstacle is (e.g. car, person, stairs, door, pole) and provides natural voice instructions.

---
---
---
---



## Flashing & Updating the ESP32-S3 Firmware (`emboni_firmware`)

The wearable device runs on the **Seeed Studio XIAO ESP32-S3 Sense**. Follow these steps to build and flash the firmware:

### Hardware Pinout Reference
| Peripheral | Pin | ESP32-S3 GPIO | Function |
| :--- | :--- | :--- | :--- |
| **Speaker** | `D1` | `GPIO 2` | PWM Transistor Audio (16kHz PCM speech & chimes) |
| **Buzzer** | `D2` | `GPIO 3` | Active Buzzer (+) |
| **Vibrator** | `D3` | `GPIO 4` | Haptic Coin Vibration Motor (PWM Power Controlled) |
| **VL53L0X SDA** | `D4` | `GPIO 5` | I2C Data (Time-of-Flight Distance Sensor) |
| **VL53L0X SCL** | `D5` | `GPIO 6` | I2C Clock (Time-of-Flight Distance Sensor) |
| **Camera** | Expansion | DVP Bus | OV2640 Camera module on XIAO Sense shield |

---

### Step 1: Configure Wi-Fi & Firebase Credentials
1. In the `emboni_firmware/` directory, create `firebase_config.h` from the template:
   ```bash
   cp emboni_firmware/firebase_config.h.example emboni_firmware/firebase_config.h
   ```
2. Open `emboni_firmware/firebase_config.h` and enter your Wi-Fi credentials and Firebase database URL:
   ```cpp
   #ifndef FIREBASE_CONFIG_H
   #define FIREBASE_CONFIG_H

   // Wi-Fi Credentials
   #define WIFI_SSID               "YOUR_WIFI_SSID"
   #define WIFI_PASSWORD           "YOUR_WIFI_PASSWORD"

   // Firebase Project Credentials
   #define FIREBASE_API_KEY        "YOUR_FIREBASE_WEB_API_KEY"
   #define FIREBASE_DATABASE_URL   "https://YOUR_PROJECT_ID-default-rtdb.firebaseio.com"
   #define FIREBASE_PROJECT_ID     "YOUR_PROJECT_ID"

   #endif // FIREBASE_CONFIG_H
   ```

---

### Step 2: Arduino IDE Setup
1. Open **Arduino IDE** (v2.0 or newer).
2. Go to **File** &rarr; **Preferences** and ensure the ESP32 board index URL is added:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
3. Go to **Tools** &rarr; **Board** &rarr; **Boards Manager**, search for `esp32` by **Espressif Systems**, and install it.
4. Select board: **`XIAO_ESP32S3`** (or `Seeed Studio XIAO ESP32S3`).
5. Configure the following board settings under **Tools**:
   * **PSRAM**: `OPI PSRAM` (Enabled — **Required** for camera & audio)
   * **Flash Size**: `8MB (64Mb)`
   * **Flash Mode**: `QIO 80MHz`
   * **Partition Scheme**: `Huge APP (3MB No OTA / 1MB SPIFFS)` or `Default 4MB with spiffs`
   * **USB CDC On Boot**: `Enabled`
   * **Upload Speed**: `921600`

---

### Step 3: Install Required Arduino Libraries
In Arduino IDE, open **Tools** &rarr; **Manage Libraries...** and install:
1. **`Adafruit_VL53L0X`** (by Adafruit)
2. **`Firebase ESP32 Client`** (by Mobizt)
3. **`ArduinoJson`** (by Benoit Blanchon, version 6.x or 7.x)

---

### Step 4: Compile & Upload
1. Connect the Seeed Studio XIAO ESP32-S3 to your computer via USB-C.
2. Select your device's COM/Serial port under **Tools** &rarr; **Port**.
3. Open `emboni_firmware/emboni_firmware.ino` and click **Upload**.
4. Open the **Serial Monitor** at **`115200` baud** to verify that the device connects to Wi-Fi, reaches Firebase, and starts the real-time safety loop.

---

## Bluetooth Audio Companion (`audio_companion`)

The **Audio Companion** is a client web application located at `audio_companion/index.html`. 

### Why the Audio Companion Was Built
While the wearable ESP32-S3 contains a small onboard transistor speaker, its audio volume and clarity can be limited in noisy outdoor environments. The Audio Companion was specifically built to allow users to **route real-time AI spoken guidance directly to Bluetooth earbuds, Bluetooth headphones, or their smartphone / laptop / tablet speakers**.

This allows a visually impaired user to keep their smartphone in their pocket with Bluetooth earphones connected, receiving discreet, crystal-clear voice instructions (e.g. *"Vehicle approaching at 2.5 meters on the right. Step left."*) without drawing attention or requiring an external amplifier on the wearable.

### Key Features
* **Bluetooth & Device Audio**: Plays spoken voice alerts through any Bluetooth audio device (AirPods, Galaxy Buds, bone conduction headphones) or phone/laptop speakers.
* **Auto-Play & Speech Synthesis**: Automatically decodes Base64 MP3 voice bundles generated by the `ai_worker` or falls back seamlessly to the browser's Web Speech API.
* **Live Camera & Telemetry HUD**: Displays real-time visual camera feed, distance measurements in millimeters/meters, hazard severity badges (Clear, Caution, Warning, Danger), and Wi-Fi RSSI.
* **Voice Alert History Log**: Maintains a chronological log of all navigation advice and obstacle alerts received from the AI worker.

### How to Set Up and Use the Audio Companion
1. **Open the App**:
   * Open `audio_companion/index.html` in any modern web browser (Google Chrome, Microsoft Edge, Safari, Firefox) on your smartphone, tablet, or laptop.
   * You can open it directly from the local file system or host it on GitHub Pages / Firebase Hosting.
2. **Connect Your Bluetooth Audio Device**:
   * Pair your Bluetooth earbuds, headphones, or external speaker to your phone/laptop in your system's Bluetooth settings.
3. **Connect to Firebase**:
   * The app is preconfigured with the default Firebase Realtime Database URL (`https://esp32s3-a8768-default-rtdb.firebaseio.com`).
   * Click the **Connect** button at the top to establish the live listener.
4. **Enable Audio**:
   * Click **"Tap to Enable Audio"** (required by mobile browsers to grant audio playback permissions).
5. **Real-Time Guidance**:
   * As the wearable captures frames and the AI worker processes them, spoken voice guidance will play wirelessly through your Bluetooth earphones in real time.

---

## Repository Structure

```
├── ai_worker/                 # Python AI Processing Pipeline
│   ├── worker.py              # Main orchestrator & Firebase listener loop
│   ├── config.py              # Configuration & .env loader
│   ├── firebase_client.py     # Firebase Admin SDK communication
│   ├── audio_tts.py           # Text-to-speech audio & 16kHz PCM encoder
│   ├── distance_utils.py      # Spatial distance formatting
│   ├── providers/             # Vision Providers (YOLO, Gemini, LM Studio)
│   ├── requirements.txt       # Python dependencies
│   ├── .env.example           # AI Worker configuration template
│   └── serviceAccountKey.json # (Your Firebase Service Account Key)
│
├── emboni_firmware/           # ESP32-S3 Arduino C++ Firmware
│   ├── emboni_firmware.ino    # Main sketch: FreeRTOS reflex task & cloud loop
│   ├── component_rules.h      # Pinouts, timing & risk threshold constants
│   ├── sensor_manager.cpp/.h  # VL53L0X ToF sensor driver & thread-safe cache
│   ├── buzzer_manager.cpp/.h  # Active buzzer pattern engine
│   ├── vibrator_manager.cpp/.h# PWM-driven haptic vibration controller
│   ├── speaker_manager.cpp/.h # LEDC 16kHz PCM audio & chime player
│   ├── camera_manager.cpp/.h  # OV2640 camera capture driver
│   ├── firebase_manager.cpp/.h# Firebase RTDB telemetry, frame push & polling
│   └── firebase_config.h.example # Template for Wi-Fi & Firebase credentials
│
└── audio_companion/           # Web-based monitoring & Bluetooth audio companion
    └── index.html             # Client dashboard
```

---

## License
This project is open source and available under the standard MIT License.
