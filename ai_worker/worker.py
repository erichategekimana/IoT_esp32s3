"""
E-Mboni AI Worker
─────────────────
Listens to Firebase RTDB for new camera frames,
sends them to Gemini Flash Vision for analysis,
and writes structured feedback back to RTDB.

Setup:
  1. pip install -r requirements.txt
  2. Create a Firebase service account:
       Firebase Console → Project Settings → Service Accounts
       → Generate new private key → save as 'serviceAccountKey.json'
       in this directory (ai_worker/).
  3. Copy .env.example → .env and paste your Gemini API key inside.
     Get a free key at https://aistudio.google.com
  4. Run: python worker.py
"""

import base64
import json
import os
import time
import traceback
from io import BytesIO
from gtts import gTTS

from dotenv import load_dotenv

# Load .env from the same directory as this script
load_dotenv(os.path.join(os.path.dirname(__file__), ".env"))

import firebase_admin
from firebase_admin import credentials, db
import google.generativeai as genai
from PIL import Image

# ─────────────────────────────────────────────────────────────────────────────
#  CONFIGURATION
# ─────────────────────────────────────────────────────────────────────────────
FIREBASE_DATABASE_URL = "https://esp32s3-a8768-default-rtdb.firebaseio.com"
SERVICE_ACCOUNT_FILE  = os.path.join(os.path.dirname(__file__), "serviceAccountKey.json")

# Loaded from ai_worker/.env — never hardcode this value
GEMINI_API_KEY = os.environ.get("GEMINI_API_KEY", "")

POLL_INTERVAL_SECONDS = 3     # How often to check for new frames
RTDB_CAMERA_PATH      = "/emboni/camera"
RTDB_FEEDBACK_PATH    = "/emboni/feedback/latest"

# Gemini prompt — keeps output short and actionable for the user
VISION_PROMPT = """You are E-Mboni, an AI assistant for a visually impaired person.
Analyze this image taken by a wearable camera facing forward.

Respond in EXACTLY this format (one line, pipe-separated):
MESSAGE|SEVERITY

Rules:
- MESSAGE: One short, actionable sentence (max 8 words). Examples:
    "Person ahead.", "Car on your left.", "Path clear.", "Stairs ahead.", 
    "Obstacle ahead. Stop.", "Vehicle approaching. Stop."
- SEVERITY: exactly one of: low | medium | high
  - low    = clear path, distant objects, no immediate concern
  - medium = nearby person/object, attention needed
  - high   = immediate hazard (close vehicle, stairs, sudden obstacle)

Do not add any other text. Only output the pipe-separated line."""

# ─────────────────────────────────────────────────────────────────────────────
#  INIT
# ─────────────────────────────────────────────────────────────────────────────
def init_firebase():
    if not os.path.exists(SERVICE_ACCOUNT_FILE):
        raise FileNotFoundError(
            f"Service account file not found: {SERVICE_ACCOUNT_FILE}\n"
            "Download it from Firebase Console → Project Settings → Service Accounts."
        )
    cred = credentials.Certificate(SERVICE_ACCOUNT_FILE)
    firebase_admin.initialize_app(cred, {"databaseURL": FIREBASE_DATABASE_URL})
    print(f"[FIREBASE] Connected to {FIREBASE_DATABASE_URL}")


def init_gemini():
    if not GEMINI_API_KEY:
        raise ValueError(
            "GEMINI_API_KEY is not set!\n"
            "1. Copy ai_worker/.env.example → ai_worker/.env\n"
            "2. Paste your key: GEMINI_API_KEY=your_key_here\n"
            "   Get a free key at https://aistudio.google.com"
        )
    genai.configure(api_key=GEMINI_API_KEY)
    
    # Active Gemini models in priority order
    candidate_models = [
        "gemini-3.6-flash",
        "gemini-flash-latest",
        "gemini-3.5-flash",
        "gemini-3-flash-preview"
    ]

    for model_name in candidate_models:
        try:
            model = genai.GenerativeModel(model_name)
            # Perform a quick verification call to ensure model is active
            model.generate_content("hello")
            print(f"[GEMINI] Gemini Vision model active & ready ({model_name}).")
            return model
        except Exception as e:
            print(f"[GEMINI] Model {model_name} unavailable ({e}), trying next...")
            continue
            
    # Fallback default
    model = genai.GenerativeModel("gemini-flash-latest")
    print("[GEMINI] Gemini Flash Vision ready (fallback: gemini-flash-latest).")
    return model


# ─────────────────────────────────────────────────────────────────────────────
#  CORE WORKER & DISTANCE / TTS HELPERS
# ─────────────────────────────────────────────────────────────────────────────
def generate_tts_b64(text: str) -> str:
    """Convert text to MP3 audio using gTTS and return Data URI base64 string."""
    if not text:
        return ""
    try:
        tts = gTTS(text=text, lang='en')
        mp3_fp = BytesIO()
        tts.write_to_fp(mp3_fp)
        mp3_fp.seek(0)
        b64_str = base64.b64encode(mp3_fp.read()).decode('utf-8')
        return f"data:audio/mp3;base64,{b64_str}"
    except Exception as e:
        print(f"[TTS] ERROR generating audio: {e}")
        return ""


def format_distance_spoken(distance_mm: int) -> str:
    """Format distance in millimeters to natural spoken meters for Bluetooth TTS."""
    if distance_mm <= 0:
        return ""
    meters = distance_mm / 1000.0
    if meters < 0.1:
        return "at close range"
    elif round(meters, 1) == 1.0:
        return "at 1 meter"
    else:
        return f"at {meters:.1f} meters"


def enhance_message_with_distance(message: str, distance_mm: int) -> str:
    """Enhance high severity message with spoken distance in meters."""
    if distance_mm <= 0:
        return message
    
    dist_str = format_distance_spoken(distance_mm)
    if not dist_str or "meter" in message.lower():
        return message

    # Insert before "Stop." if present for natural speech readability
    if message.endswith(". Stop."):
        prefix = message[:-7]
        return f"{prefix} {dist_str}. Stop."
    elif message.endswith(" Stop."):
        prefix = message[:-6]
        return f"{prefix} {dist_str}. Stop."
    elif message.endswith("."):
        return f"{message[:-1]} {dist_str}."
    else:
        return f"{message} {dist_str}."


def analyze_frame(model, b64_string: str, distance_mm: int = -1) -> dict:
    """Decode base64 JPEG, send to Gemini, parse response."""
    # Decode image
    img_bytes = base64.b64decode(b64_string)
    img = Image.open(BytesIO(img_bytes)).convert("RGB")

    # Pass distance sensor reading to Gemini Vision context if available
    prompt = VISION_PROMPT
    if distance_mm > 0:
        meters = distance_mm / 1000.0
        prompt += f"\nNote: Distance sensor reading is {distance_mm} mm ({meters:.1f} meters)."

    # Call Gemini Flash Vision
    response = model.generate_content([prompt, img])
    raw = response.text.strip()

    # Parse pipe-separated response
    parts = raw.split("|")
    if len(parts) == 2:
        message  = parts[0].strip()
        severity = parts[1].strip().lower()
        if severity not in ("low", "medium", "high"):
            severity = "medium"
    else:
        # Fallback if Gemini didn't follow format
        message  = raw[:50] if raw else "Unable to analyze."
        severity = "medium"

    # Add spoken distance information to High severity warnings
    if severity == "high" and distance_mm > 0:
        message = enhance_message_with_distance(message, distance_mm)

    return {"message": message, "severity": severity}


def run_worker(model):
    """Main polling loop."""
    camera_ref   = db.reference(RTDB_CAMERA_PATH)
    feedback_ref = db.reference(RTDB_FEEDBACK_PATH)

    last_frame_id = None
    print(f"[WORKER] Polling every {POLL_INTERVAL_SECONDS}s. Waiting for frames...\n")

    while True:
        try:
            camera_data = camera_ref.get()

            if camera_data is None:
                time.sleep(POLL_INTERVAL_SECONDS)
                continue

            frame_id    = camera_data.get("frame_id")
            b64         = camera_data.get("latest_frame_b64")
            distance_mm = camera_data.get("distance_mm", -1)

            # Fallback check if distance_mm is in /emboni/sensor_data
            if distance_mm is None or distance_mm < 0:
                sensor_data = db.reference("/emboni/sensor_data").get()
                if isinstance(sensor_data, dict):
                    distance_mm = sensor_data.get("distance_mm", -1)

            # Only process if this is a new frame
            if frame_id and frame_id != last_frame_id and b64:
                dist_info = f" (dist:{distance_mm}mm)" if distance_mm > 0 else ""
                print(f"[WORKER] New frame detected: {frame_id}{dist_info}")
                last_frame_id = frame_id

                result = analyze_frame(model, b64, distance_mm=distance_mm)
                audio_b64 = generate_tts_b64(result["message"])

                # Write feedback back to RTDB
                feedback_ref.set({
                    "message":   result["message"],
                    "severity":  result["severity"],
                    "frame_id":  frame_id,
                    "timestamp": str(int(time.time())),
                    "audio_b64": audio_b64
                })

                audio_status = " (Audio TTS ready)" if audio_b64 else ""
                print(f"[WORKER] Feedback written → \"{result['message']}\" [{result['severity']}]" + audio_status)

        except Exception as e:
            print(f"[WORKER] ERROR: {e}")
            traceback.print_exc()

        time.sleep(POLL_INTERVAL_SECONDS)


# ─────────────────────────────────────────────────────────────────────────────
#  ENTRY POINT
# ─────────────────────────────────────────────────────────────────────────────
if __name__ == "__main__":
    print("╔══════════════════════════════════╗")
    print("║   E-Mboni AI Worker Starting...  ║")
    print("╚══════════════════════════════════╝\n")

    init_firebase()
    model = init_gemini()
    run_worker(model)
