#!/usr/bin/env python3
"""
E-Mboni Modular AI Worker Pipeline
==================================
Listens for camera frames uploaded to Firebase RTDB by the XIAO ESP32-S3,
processes images using the configured AI Provider (YOLO, Gemini, LM Studio),
formats distance alerts, generates gTTS voice audio, and syncs feedback back.
"""

import os
import sys
import base64
import time
import traceback
from io import BytesIO
from PIL import Image

# Ensure project root is in sys.path so worker can be executed from any directory
PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

from ai_worker.config import (
    AI_PROVIDER,
    YOLO_MODEL,
    YOLO_MODELS_DIR,
    POLL_INTERVAL_SECONDS
)
from ai_worker.firebase_client import (
    init_firebase,
    fetch_latest_camera_data,
    get_latest_distance,
    write_feedback
)
from ai_worker.audio_tts import generate_tts_b64
from ai_worker.providers import get_vision_provider


def run_worker():
    """Main polling loop orchestrator."""
    print(f"\n[WORKER] Initializing AI Provider ({AI_PROVIDER.upper()})...")
    provider = get_vision_provider(
        provider_name=AI_PROVIDER,
        model_name=YOLO_MODEL,
        models_dir=YOLO_MODELS_DIR
    )

    init_firebase()

    last_frame_id = None
    print(f"\n[WORKER] Polling Firebase every {POLL_INTERVAL_SECONDS}s. Waiting for frames...\n")

    while True:
        try:
            camera_data = fetch_latest_camera_data()

            if camera_data is None:
                time.sleep(POLL_INTERVAL_SECONDS)
                continue

            frame_id    = camera_data.get("frame_id")
            b64         = camera_data.get("latest_frame_b64")
            distance_mm = camera_data.get("distance_mm", -1)

            # Fallback check if distance_mm is in /emboni/sensor_data
            if distance_mm is None or distance_mm < 0:
                distance_mm = get_latest_distance()

            # Only process if this is a new frame
            if frame_id and frame_id != last_frame_id and b64:
                dist_info = f" (dist:{distance_mm}mm)" if distance_mm > 0 else ""
                print(f"[WORKER] New frame detected: {frame_id}{dist_info}")
                last_frame_id = frame_id

                # Decode base64 image
                img_bytes = base64.b64decode(b64)
                img = Image.open(BytesIO(img_bytes)).convert("RGB")

                # Analyze scene using active provider
                result = provider.analyze(img, distance_mm=distance_mm)
                
                # Generate spoken MP3 Base64 audio string
                audio_b64 = generate_tts_b64(result["message"])

                # Write feedback back to Firebase RTDB
                write_feedback(
                    message=result["message"],
                    severity=result["severity"],
                    frame_id=frame_id,
                    timestamp=str(int(time.time())),
                    audio_b64=audio_b64
                )

                audio_status = " (Audio TTS ready)" if audio_b64 else ""
                print(f"[WORKER] Feedback written → \"{result['message']}\" [{result['severity']}]" + audio_status)

        except Exception as e:
            print(f"[WORKER] ERROR: {e}")
            traceback.print_exc()

        time.sleep(POLL_INTERVAL_SECONDS)


if __name__ == "__main__":
    print("╔══════════════════════════════════════════════════════╗")
    print("║      E-Mboni Modular AI Vision Worker Active        ║")
    print("╚══════════════════════════════════════════════════════╝")
    run_worker()
