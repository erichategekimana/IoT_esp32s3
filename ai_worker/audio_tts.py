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

        # 2. Voice-Optimized 16-bit to 8-bit 16,000 Hz Mono PCM with crystal treble clarity
        # - atempo=1.15: Fast, crisp assistive navigation cadence
        # - highpass=320: Removes low-frequency mud that causes miniature speaker cones to wobble/distort
        # - lowpass=7500: Opens the full 7.5 kHz acoustic bandwidth (restores crisp "s", "t", "th", "ch" sounds)
        # - treble=g=6:f=4000: High-shelf treble boost for razor-sharp consonant definition
        # - compand + volume=2.8: Maximizes acoustic loudness without clipping distortion
        filter_str = (
            'silenceremove=1:0:-40dB,'
            'atempo=1.15,'
            'highpass=f=320,'
            'lowpass=f=7500,'
            'treble=g=6:f=4000,'
            'compand=attacks=0.01:decays=0.05:points=-50/-40|-20/-2|0/0,'
            'volume=2.8,'
            'alimiter=limit=0.98'
        )

        proc = subprocess.Popen(
            [
                'ffmpeg', '-y', '-i', 'pipe:0',
                '-af', filter_str,
                '-f', 'u8', '-ar', '16000', '-ac', '1',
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




