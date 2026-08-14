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
