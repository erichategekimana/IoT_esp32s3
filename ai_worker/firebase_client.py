import os
import sys

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

import firebase_admin
from firebase_admin import credentials, db
from ai_worker.config import FIREBASE_DATABASE_URL, SERVICE_ACCOUNT_FILE, RTDB_CAMERA_PATH, RTDB_FEEDBACK_PATH

def init_firebase():
    """Initialize Firebase Admin SDK app."""
    if not os.path.exists(SERVICE_ACCOUNT_FILE):
        raise FileNotFoundError(
            f"Service account file not found: {SERVICE_ACCOUNT_FILE}\n"
            "Download it from Firebase Console → Project Settings → Service Accounts."
        )
    if not firebase_admin._apps:
        cred = credentials.Certificate(SERVICE_ACCOUNT_FILE)
        firebase_admin.initialize_app(cred, {"databaseURL": FIREBASE_DATABASE_URL})
        print(f"[FIREBASE] Connected to {FIREBASE_DATABASE_URL}")


def fetch_latest_camera_data() -> dict:
    """Fetch camera object from RTDB."""
    return db.reference(RTDB_CAMERA_PATH).get()


def get_latest_distance() -> int:
    """Fetch distance_mm from sensor_data node if available."""
    sensor_data = db.reference("/emboni/sensor_data").get()
    if isinstance(sensor_data, dict):
        return sensor_data.get("distance_mm", -1)
    return -1


def write_feedback(message: str, severity: str, frame_id: str, timestamp: str, audio_b64: str = "", audio_pcm_b64: str = ""):
    """
    Write AI feedback to RTDB with isolated payload architecture:
      - RTDB_FEEDBACK_PATH (/emboni/feedback/latest): Strictly lightweight metadata (~120 bytes)
      - /emboni/feedback/audio: Dedicated audio payload node (PCM for ESP32, MP3 for Web)
    """
    # 1. Write strictly lightweight feedback metadata
    feedback_ref = db.reference(RTDB_FEEDBACK_PATH)
    payload = {
        "message": message,
        "severity": severity,
        "frame_id": frame_id,
        "timestamp": timestamp,
        "audio_ready": bool(audio_pcm_b64)
    }
    feedback_ref.set(payload)

    # 2. Write dedicated audio payloads node
    if audio_pcm_b64 or audio_b64:
        audio_ref = db.reference("/emboni/feedback/audio")
        audio_ref.set({
            "pcm_b64": audio_pcm_b64,
            "mp3_b64": audio_b64,
            "timestamp": timestamp
        })


