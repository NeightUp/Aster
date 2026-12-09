"""Generate small Aster-owned WAV fixtures without audio hardware."""
import math
from pathlib import Path
import struct
import wave

root = Path(__file__).resolve().parents[1] / "Tests" / "Fixtures"
for name, channels, rate in [("Tone.wav", 2, 48000), ("MonoTone.wav", 1, 24000)]:
    with wave.open(str(root / name), "wb") as output:
        output.setnchannels(channels)
        output.setsampwidth(2)
        output.setframerate(rate)
        output.writeframes(b"".join(struct.pack("<h", round(8192 * math.sin(2 * math.pi * 440 * frame / rate))) * channels
                                   for frame in range(rate // 10)))
print("Generated stereo and mono 440 Hz WAV fixtures.")
