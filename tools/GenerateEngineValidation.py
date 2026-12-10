"""Generate the integrated validation project from the shared physics gallery."""
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1] / "Examples"
scene = json.loads((root / "Input.aster.json").read_text(encoding="utf-8"))
controller = scene["entities"][-1]["components"]
controller["Tag"]["name"] = "Engine validation controller"
controller["Script"]["asset"] = "Scripts/EngineValidation.lua"
controller["DirectionalLight"] = {"color": [1, 0.9, 0.8], "intensity": 2}
controller["AudioSource"] = {"asset": "Assets/Tone.wav", "volume": 0.1,
                             "loop": True, "spatial": False, "autoPlay": False}
scene["entities"].append({"id": "0b4d5bb5-54e8-4e7d-9e00-000000000601", "components": {
    "Tag": {"name": "Transparent overlap cards"},
    "Transform": {"position": [0, 0, 2], "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
    "MeshRenderer": {"asset": "Assets/Transparency.gltf", "mesh": 0}}})
project = {"format": "aster.project", "version": 1, "name": "Aster Engine Validation",
           "startScene": "EngineValidation.aster.json"}
recipe = {"format": "aster.export", "version": 1, "scenes": ["Prefabs/Sphere.aster.json"],
          "assets": ["Assets/README.md", "Assets/MaterialGallery.glb", "Assets/StudioSmall09_1k.hdr",
                     "Assets/Tone.wav", "Assets/Transparency.gltf", "Scripts/EngineValidation.lua", "Scripts/Bounce.lua"]}
for name, data in (("EngineValidation.aster.json", scene), ("EngineValidation.asterproject", project),
                   ("EngineValidation.asterexport", recipe)):
    (root / name).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
