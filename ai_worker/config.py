import os
from dotenv import load_dotenv

# Load .env from the root of ai_worker/
ENV_PATH = os.path.join(os.path.dirname(__file__), ".env")
load_dotenv(ENV_PATH)

# Firebase Settings
FIREBASE_DATABASE_URL = os.getenv("FIREBASE_DATABASE_URL", "https://esp32s3-a8768-default-rtdb.firebaseio.com")
SERVICE_ACCOUNT_FILE  = os.getenv("SERVICE_ACCOUNT_FILE", os.path.join(os.path.dirname(__file__), "serviceAccountKey.json"))

# Worker Settings
POLL_INTERVAL_SECONDS = float(os.getenv("POLL_INTERVAL_SECONDS", "0.5"))
RTDB_CAMERA_PATH      = os.getenv("RTDB_CAMERA_PATH", "/emboni/camera")
RTDB_FEEDBACK_PATH    = os.getenv("RTDB_FEEDBACK_PATH", "/emboni/feedback/latest")

# AI Provider Settings ("yolo" | "gemini" | "lmstudio")
AI_PROVIDER           = os.getenv("AI_PROVIDER", "yolo").lower()

# YOLO Specific Settings
YOLO_MODEL            = os.getenv("YOLO_MODEL", "yolov8n.pt")
YOLO_MODELS_DIR       = os.getenv("YOLO_MODELS_DIR", "/home/eric/yolo_local")

# Gemini Specific Settings
GEMINI_API_KEY        = os.getenv("GEMINI_API_KEY", "")

# LM Studio Specific Settings
LMSTUDIO_API_URL      = os.getenv("LMSTUDIO_API_URL", "http://localhost:1234/v1")
