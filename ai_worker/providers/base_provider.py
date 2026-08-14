from abc import ABC, abstractmethod
from PIL import Image

class BaseVisionProvider(ABC):
    """Abstract Base Class for pluggable E-Mboni Vision AI providers."""
    
    @abstractmethod
    def analyze(self, image: Image.Image, distance_mm: int = -1) -> dict:
        """
        Analyze input image frame and optional distance measurement.
        
        Returns:
            dict: {
                "message": str,   # Actionable feedback string (e.g. "Obstacle ahead. Stop.")
                "severity": str   # "low" | "medium" | "high"
            }
        """
        pass
