"""Generate the Aster-owned falling-spheres scene using material gallery assets."""
import json
import copy
import math
from pathlib import Path

root = Path(__file__).resolve().parents[1] / "Examples"


def transform(position, rotation=None):
    return {"position": position, "rotation": rotation or [1, 0, 0, 0], "scale": [1, 1, 1]}


def rigid(motion, mass=1):
    return {"motion": motion, "mass": mass, "friction": 0.5, "restitution": 0,
            "gravityScale": 1, "sensor": False, "continuous": True, "linearVelocity": [0, 0, 0]}


entities = [
    {"id": "0b4d5bb5-54e8-4e7d-9e00-000000000300", "components": {
        "Tag": {"name": "Physics camera"},
        "Transform": transform([0, 3, 12], [math.cos(-0.1), math.sin(-0.1), 0, 0]),
        "Camera": {"verticalFov": math.pi / 3, "near": 0.1, "far": 100}}},
    {"id": "0b4d5bb5-54e8-4e7d-9e00-000000000301", "components": {
        "Tag": {"name": "Studio and rendering"},
        "Environment": {"asset": "Assets/StudioSmall09_1k.hdr", "intensity": 1, "rotation": 0},
        "RenderSettings": {"exposure": 0, "shadows": True,
                           "ambientOcclusion": {"enabled": True, "radius": 0.5, "bias": 0.02, "strength": 1}}}},
    {"id": "0b4d5bb5-54e8-4e7d-9e00-000000000302", "components": {
        "Tag": {"name": "Static floor"}, "Transform": transform([0, 0, 0]),
        "MeshRenderer": {"asset": "Assets/MaterialGallery.glb", "mesh": 6},
        "RigidBody": rigid("static"), "Collider": {"shape": "box", "halfExtents": [4, 0.001, 2]}}},
]
for index, mesh in enumerate([0, 1, 3]):
    entities.append({"id": f"0b4d5bb5-54e8-4e7d-9e00-00000000031{index}", "components": {
        "Tag": {"name": f"Falling sphere {index + 1}"}, "Transform": transform([(index - 1) * 2.3, 3 + index * 2, 0]),
        "MeshRenderer": {"asset": "Assets/MaterialGallery.glb", "mesh": mesh},
        "RigidBody": rigid("dynamic", index + 1), "Collider": {"shape": "sphere", "radius": 1}}})

(root / "Physics.aster.json").write_text(json.dumps({
    "format": "aster.scene", "version": 1, "entities": entities}, indent=2) + "\n", encoding="utf-8")
(root / "Physics.asterproject").write_text(json.dumps({
    "format": "aster.project", "version": 1, "name": "Aster falling spheres", "startScene": "Physics.aster.json"},
    indent=2) + "\n", encoding="utf-8")
print("Generated the falling-spheres scene and project.")

for entity in entities[3:]:
    entity["components"]["Script"] = {"asset": "Scripts/Bounce.lua"}
(root / "ScriptedPhysics.aster.json").write_text(json.dumps({
    "format": "aster.scene", "version": 1, "entities": entities}, indent=2) + "\n", encoding="utf-8")
(root / "ScriptedPhysics.asterproject").write_text(json.dumps({
    "format": "aster.project", "version": 1, "name": "Aster scripted physics", "startScene": "ScriptedPhysics.aster.json"},
    indent=2) + "\n", encoding="utf-8")

prefab = copy.deepcopy(entities[3])
prefab["id"] = "0b4d5bb5-54e8-4e7d-9e00-000000000400"
prefab["components"]["Transform"]["position"] = [0, 3, 0]
(root / "Prefabs").mkdir(exist_ok=True)
(root / "Prefabs" / "Sphere.aster.json").write_text(json.dumps({
    "format": "aster.scene", "version": 1, "entities": [prefab]}, indent=2) + "\n", encoding="utf-8")
spawned = entities[:3] + [{"id": "0b4d5bb5-54e8-4e7d-9e00-000000000303", "components": {
    "Tag": {"name": "Sphere spawner"}, "Script": {"asset": "Scripts/SpawnSpheres.lua"}}}]
(root / "PrefabPhysics.aster.json").write_text(json.dumps({
    "format": "aster.scene", "version": 1, "entities": spawned}, indent=2) + "\n", encoding="utf-8")
(root / "PrefabPhysics.asterproject").write_text(json.dumps({
    "format": "aster.project", "version": 1, "name": "Aster prefab physics", "startScene": "PrefabPhysics.aster.json"},
    indent=2) + "\n", encoding="utf-8")

pawn = copy.deepcopy(entities[3])
pawn["id"] = "0b4d5bb5-54e8-4e7d-9e00-000000000600"
pawn["components"]["Tag"]["name"] = "Input pawn"
pawn["components"]["Transform"]["position"] = [0, 1, 0]
pawn["components"]["Script"]["asset"] = "Scripts/Input.lua"
del pawn["components"]["RigidBody"]
del pawn["components"]["Collider"]
(root / "Input.aster.json").write_text(json.dumps({"format": "aster.scene", "version": 1,
    "entities": entities[:3] + [pawn]}, indent=2) + "\n", encoding="utf-8")
(root / "Input.asterproject").write_text(json.dumps({"format": "aster.project", "version": 1,
    "name": "Aster input demo", "startScene": "Input.aster.json"}, indent=2) + "\n", encoding="utf-8")
