import base64
import requests
from io import BytesIO
from PIL import Image
from ai_worker.providers.base_provider import BaseVisionProvider
from ai_worker.distance_utils import enhance_message_with_distance

VISION_PROMPT = """You are E-Mboni, an AI assistant for a visually impaired person.
Analyze this image taken by a wearable camera facing forward.

Respond in EXACTLY this format (one line, pipe-separated):
MESSAGE|SEVERITY

Rules:
- MESSAGE: One short, actionable sentence (max 8 words).
- SEVERITY: low | medium | high
Do not add any other text."""

class LMStudioVisionProvider(BaseVisionProvider):
    """Local LM Studio / OpenAI-compatible Vision Provider."""

    def __init__(self, api_url: str = "http://localhost:1234/v1"):
        self.api_url = api_url.rstrip("/") + "/chat/completions"
        print(f"[LMSTUDIO] Connected to local server at {self.api_url}")

    def analyze(self, image: Image.Image, distance_mm: int = -1) -> dict:
        buffered = BytesIO()
        image.save(buffered, format="JPEG")
        img_b64 = base64.b64encode(buffered.getvalue()).decode("utf-8")

        prompt = VISION_PROMPT
        if distance_mm > 0:
            prompt += f"\nDistance: {distance_mm} mm."

        payload = {
            "model": "local-model",
            "messages": [
                {
                    "role": "user",
                    "content": [
                        {"type": "text", "text": prompt},
                        {"type": "image_url", "image_url": {"url": f"data:image/jpeg;base64,{img_b64}"}}
                    ]
                }
            ],
            "max_tokens": 100
        }

        try:
            res = requests.post(self.api_url, json=payload, timeout=10)
            res.raise_for_status()
            data = res.json()
            raw = data["choices"][0]["message"]["content"].strip()
            
            parts = raw.split("|")
            if len(parts) == 2:
                message  = parts[0].strip()
                severity = parts[1].strip().lower()
            else:
                message  = raw[:50]
                severity = "medium"
        except Exception as e:
            print(f"[LMSTUDIO] Request failed: {e}")
            message = "Unable to analyze local scene."
            severity = "medium"

        if severity == "high" and distance_mm > 0:
            message = enhance_message_with_distance(message, distance_mm)

        return {"message": message, "severity": severity}
