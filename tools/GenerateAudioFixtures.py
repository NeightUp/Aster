"""Generate small Aster-owned WAV fixtures without audio hardware."""
import math
from pathlib import Path
import struct
import wave
import json

root = Path(__file__).resolve().parents[1] / "Tests" / "Fixtures"
for name, channels, rate in [("Tone.wav", 2, 48000), ("MonoTone.wav", 1, 24000)]:
    with wave.open(str(root / name), "wb") as output:
        output.setnchannels(channels)
        output.setsampwidth(2)
        output.setframerate(rate)
        output.writeframes(b"".join(struct.pack("<h", round(8192 * math.sin(2 * math.pi * 440 * frame / rate))) * channels
                                   for frame in range(rate // 10)))
print("Generated stereo and mono 440 Hz WAV fixtures.")
examples = root.parents[1] / "Examples"
(examples / "Assets" / "Tone.wav").write_bytes((root / "Tone.wav").read_bytes())
entity = {"id": "0b4d5bb5-54e8-4e7d-9e00-000000000500", "components": {
    "Tag": {"name": "Scripted audio"}, "Script": {"asset": "Scripts/Audio.lua"},
    "AudioSource": {"asset": "Assets/Tone.wav", "volume": 0.2, "loop": True, "spatial": False, "autoPlay": False}}}
(examples / "Audio.aster.json").write_text(json.dumps({"format": "aster.scene", "version": 1, "entities": [entity]}, indent=2) + "\n", encoding="utf-8")
(examples / "Audio.asterproject").write_text(json.dumps({"format": "aster.project", "version": 1,
    "name": "Aster scripted audio", "startScene": "Audio.aster.json"}, indent=2) + "\n", encoding="utf-8")
