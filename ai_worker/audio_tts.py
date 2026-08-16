import base64
import subprocess
from io import BytesIO
from gtts import gTTS

def generate_tts_bundle(text: str) -> tuple[str, str]:
    """
    Generate both:
      1. audio_mp3_b64: Data URI for web companion.
      2. audio_pcm_b64: Raw unsigned 8-bit mono 8000Hz PCM base64 string for ESP32-S3 speaker.
    """
    if not text:
        return "", ""

    try:
        tts = gTTS(text=text, lang='en')
        mp3_fp = BytesIO()
        tts.write_to_fp(mp3_fp)
        mp3_bytes = mp3_fp.getvalue()

        # 1. MP3 Base64 for Web Companion
        mp3_b64 = f"data:audio/mp3;base64,{base64.b64encode(mp3_bytes).decode('utf-8')}"

        # 2. Voice-Optimized 8-bit 8000 Hz Mono PCM with speech bandpass & dynamic volume boost
        # Highpass (250Hz) removes inaudible bass draining phone speaker coil;
        # Compand + Volume boost + Peak Limiter pushes speech amplitude to full 0-255 dynamic range.
        proc = subprocess.Popen(
            [
                'ffmpeg', '-y', '-i', 'pipe:0',
                '-af', 'silenceremove=1:0:-40dB,highpass=f=250,lowpass=f=3600,compand=attacks=0.01:decays=0.08:points=-50/-50|-25/-5|0/0,volume=2.5,alimiter=limit=0.99',
                '-f', 'u8', '-ar', '8000', '-ac', '1',
                'pipe:1'
            ],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL
        )
        pcm_bytes, _ = proc.communicate(input=mp3_bytes)
        pcm_b64 = base64.b64encode(pcm_bytes).decode('utf-8')

        return mp3_b64, pcm_b64
    except Exception as e:
        print(f"[TTS] ERROR generating audio bundle: {e}")
        return "", ""


