import os
import sys

PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

from ai_worker.providers.base_provider import BaseVisionProvider
from ai_worker.providers.yolo_provider import YOLOVisionProvider
from ai_worker.providers.gemini_provider import GeminiVisionProvider
from ai_worker.providers.lmstudio_provider import LMStudioVisionProvider

def get_vision_provider(provider_name: str = "yolo", model_name: str = "yolov8n.pt", models_dir: str = "/home/eric/yolo_local") -> BaseVisionProvider:
    """Factory function to instantiate the requested AI Vision Provider."""
    name = (provider_name or "yolo").lower()
    
    if name == "yolo":
        return YOLOVisionProvider(model_name=model_name, models_dir=models_dir)
    elif name == "gemini":
        return GeminiVisionProvider()
    elif name == "lmstudio":
        return LMStudioVisionProvider()
    else:
        print(f"[PROVIDER] Unknown provider '{provider_name}', falling back to YOLO ({model_name}).")
        return YOLOVisionProvider(model_name=model_name, models_dir=models_dir)
