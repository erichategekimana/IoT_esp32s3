import os
from PIL import Image
from ai_worker.providers.base_provider import BaseVisionProvider
from ai_worker.distance_utils import enhance_message_with_distance

class YOLOVisionProvider(BaseVisionProvider):
    """Local Ultralytics YOLO Vision Provider for high-speed object detection."""
    
    def __init__(self, model_name: str = "yolov8n.pt", models_dir: str = "/home/eric/yolo_local"):
        from ultralytics import YOLO
        
        # Determine full model path
        if os.path.exists(model_name):
            full_path = model_name
        elif os.path.exists(os.path.join(models_dir, model_name)):
            full_path = os.path.join(models_dir, model_name)
        else:
            full_path = os.path.join(models_dir, model_name)

        print(f"[YOLO] Loading model weights from: {full_path}")
        self.model = YOLO(full_path)
        print(f"[YOLO] Model {model_name} loaded successfully.")

    def analyze(self, image: Image.Image, distance_mm: int = -1) -> dict:
        """Run YOLO object detection on image frame and parse response."""
        # Convert image to RGB if needed
        if image.mode != "RGB":
            image = image.convert("RGB")
            
        width, height = image.size
        frame_area = width * height if width and height else 1

        # Run inference (suppress verbose logs)
        results = self.model(image, verbose=False)
        
        if not results or len(results) == 0 or len(results[0].boxes) == 0:
            return {"message": "Path clear.", "severity": "low"}

        boxes = results[0].boxes
        detections = []

        for box in boxes:
            conf = float(box.conf[0])
            if conf < 0.35:
                continue

            cls_id = int(box.cls[0])
            cls_name = self.model.names.get(cls_id, "object")
            
            x1, y1, x2, y2 = box.xyxy[0].tolist()
            box_area = (x2 - x1) * (y2 - y1)
            coverage = box_area / frame_area
            center_x = (x1 + x2) / 2.0

            if center_x < width * 0.35:
                position = "on your left"
            elif center_x > width * 0.65:
                position = "on your right"
            else:
                position = "directly ahead"

            detections.append({
                "class": cls_name,
                "conf": conf,
                "coverage": coverage,
                "position": position
            })

        if not detections:
            return {"message": "Path clear.", "severity": "low"}

        # Sort detections by coverage (largest/closest first)
        detections.sort(key=lambda d: d["coverage"], reverse=True)
        top = detections[0]

        hazard_classes = {"person", "car", "bus", "truck", "motorcycle", "bicycle", "stairs", "door", "stop sign", "traffic light"}
        name = top["class"].capitalize()
        pos = top["position"]
        coverage = top["coverage"]

        # Determine severity & action
        if top["class"] in hazard_classes and (coverage > 0.15 or (distance_mm > 0 and distance_mm <= 1200)):
            severity = "high"
            message = f"{name} {pos}. Stop."
        elif coverage > 0.10:
            severity = "medium"
            message = f"{name} {pos}."
        elif coverage > 0.04:
            severity = "medium"
            message = f"{name} {pos}."
        else:
            severity = "low"
            message = f"{name} {pos}."

        # Add spoken distance for high severity warnings if available
        if severity == "high" and distance_mm > 0:
            message = enhance_message_with_distance(message, distance_mm)

        return {"message": message, "severity": severity}
