"""Check the public CLI inspection result without opening referenced assets."""
import argparse
import json
from pathlib import Path
import subprocess
import uuid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tool", type=Path)
    parser.add_argument("scene", type=Path)
    parser.add_argument("scratch", type=Path)
    args = parser.parse_args()

    def inspect(path):
        result = subprocess.run([str(args.tool.resolve()), "inspect", str(path)],
                                capture_output=True, text=True, encoding="utf-8", timeout=15, check=True)
        data = json.loads(result.stdout)
        if data["format"] != "aster.result" or data["version"] != 1 or not data["ok"]:
            raise RuntimeError("Unexpected inspection envelope")
        return data

    original = args.scene.read_bytes()
    source = json.loads(original)
    result = inspect(args.scene)
    if result["entityCount"] != len(source["entities"]) or len(result["entities"]) != len(source["entities"]):
        raise RuntimeError("Inspection changed entity count")
    all_components = set()
    for authored, inspected in zip(source["entities"], result["entities"]):
        names = inspected["components"]
        if inspected["id"] != authored["id"] or set(names) != set(authored["components"]) or len(names) != len(set(names)):
            raise RuntimeError("Inspection omitted components or changed entity order")
        if inspected["name"] != authored["components"]["Tag"]["name"]:
            raise RuntimeError("Inspection changed entity names")
        all_components.update(names)
    if all_components != {"Tag", "Transform", "Camera", "MeshRenderer", "Environment", "DirectionalLight",
                          "RenderSettings", "RigidBody", "Collider", "Script", "AudioSource"}:
        raise RuntimeError("The integration fixture does not cover all supported components")
    if args.scene.read_bytes() != original:
        raise RuntimeError("Inspection changed its input")

    root = args.scratch.resolve() / str(uuid.uuid4())
    root.mkdir(parents=True)
    untagged = root / "Untagged.json"
    untagged.write_text(json.dumps({"format": "aster.scene", "version": 1, "entities": [{
        "id": "0b4d5bb5-54e8-4e7d-9e00-000000000777", "components": {
            "Camera": {"verticalFov": 1, "near": 0.1, "far": 100},
            "AudioSource": {"asset": "Missing.wav", "volume": 1, "loop": False, "spatial": False, "autoPlay": False}
        }}]}), encoding="utf-8")
    entity = inspect(untagged)["entities"][0]
    if "name" in entity or set(entity["components"]) != {"Camera", "AudioSource"}:
        raise RuntimeError("Untagged entity inspection invented a tag or lost its components")
    print("All component types, entity identity/order, optional tags and asset-free inspection passed")


if __name__ == "__main__":
    main()
