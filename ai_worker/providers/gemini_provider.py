import os
from PIL import Image
import google.generativeai as genai
from ai_worker.providers.base_provider import BaseVisionProvider
from ai_worker.distance_utils import enhance_message_with_distance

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

class GeminiVisionProvider(BaseVisionProvider):
    """Google Gemini Flash Vision AI Provider."""

    def __init__(self, api_key: str = ""):
        if not api_key:
            api_key = os.getenv("GEMINI_API_KEY", "")
        if not api_key:
            raise ValueError("GEMINI_API_KEY is not set!")
            
        genai.configure(api_key=api_key)
        
        candidate_models = [
            "gemini-3.6-flash",
            "gemini-flash-latest",
            "gemini-3.5-flash",
            "gemini-3-flash-preview"
        ]

        self.model = None
        for model_name in candidate_models:
            try:
                m = genai.GenerativeModel(model_name)
                m.generate_content("hello")
                self.model = m
                print(f"[GEMINI] Gemini Vision model active & ready ({model_name}).")
                break
            except Exception as e:
                print(f"[GEMINI] Model {model_name} unavailable ({e}), trying next...")

        if self.model is None:
            self.model = genai.GenerativeModel("gemini-flash-latest")

    def analyze(self, image: Image.Image, distance_mm: int = -1) -> dict:
        prompt = VISION_PROMPT
        if distance_mm > 0:
            meters = distance_mm / 1000.0
            prompt += f"\nNote: Distance sensor reading is {distance_mm} mm ({meters:.1f} meters)."

        response = self.model.generate_content([prompt, image])
        raw = response.text.strip()

        parts = raw.split("|")
        if len(parts) == 2:
            message  = parts[0].strip()
            severity = parts[1].strip().lower()
            if severity not in ("low", "medium", "high"):
                severity = "medium"
        else:
            message  = raw[:50] if raw else "Unable to analyze."
            severity = "medium"

        if severity == "high" and distance_mm > 0:
            message = enhance_message_with_distance(message, distance_mm)

        return {"message": message, "severity": severity}
