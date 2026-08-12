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
    
    # Try active Gemini models in priority order
    for model_name in ["gemini-2.5-flash", "gemini-flash-latest", "gemini-1.5-flash-latest"]:
        try:
            model = genai.GenerativeModel(model_name)
            print(f"[GEMINI] Gemini Vision model ready ({model_name}).")
            return model
        except Exception as e:
            continue
            
    # Fallback default
    model = genai.GenerativeModel("gemini-2.5-flash")
    print("[GEMINI] Gemini 2.5 Flash Vision ready.")
    return model


# ─────────────────────────────────────────────────────────────────────────────
#  CORE WORKER
# ─────────────────────────────────────────────────────────────────────────────
def analyze_frame(model, b64_string: str) -> dict:
    """Decode base64 JPEG, send to Gemini, parse response."""
    # Decode image
    img_bytes = base64.b64decode(b64_string)
    img = Image.open(BytesIO(img_bytes)).convert("RGB")

    # Call Gemini Flash Vision
    response = model.generate_content([VISION_PROMPT, img])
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

    return {"message": message, "severity": severity}


def run_worker(model):
    """Main polling loop."""
    camera_ref  = db.reference(RTDB_CAMERA_PATH)
    feedback_ref = db.reference(RTDB_FEEDBACK_PATH)

    last_frame_id = None
    print(f"[WORKER] Polling every {POLL_INTERVAL_SECONDS}s. Waiting for frames...\n")

    while True:
        try:
            camera_data = camera_ref.get()

            if camera_data is None:
                time.sleep(POLL_INTERVAL_SECONDS)
                continue

            frame_id = camera_data.get("frame_id")
            b64      = camera_data.get("latest_frame_b64")

            # Only process if this is a new frame
            if frame_id and frame_id != last_frame_id and b64:
                print(f"[WORKER] New frame detected: {frame_id}")
                last_frame_id = frame_id

                result = analyze_frame(model, b64)

                # Write feedback back to RTDB
                feedback_ref.set({
                    "message":   result["message"],
                    "severity":  result["severity"],
                    "frame_id":  frame_id,
                    "timestamp": str(int(time.time()))
                })

                print(f"[WORKER] Feedback written → \"{result['message']}\" [{result['severity']}]")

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
