import base64
from io import BytesIO
from gtts import gTTS

def generate_tts_b64(text: str) -> str:
    """Convert text to MP3 audio using gTTS and return Data URI base64 string."""
    if not text:
        return ""
    try:
        tts = gTTS(text=text, lang='en')
        mp3_fp = BytesIO()
        tts.write_to_fp(mp3_fp)
        mp3_fp.seek(0)
        b64_str = base64.b64encode(mp3_fp.read()).decode('utf-8')
        return f"data:audio/mp3;base64,{b64_str}"
    except Exception as e:
        print(f"[TTS] ERROR generating audio: {e}")
        return ""
