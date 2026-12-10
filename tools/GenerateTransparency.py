"""Generate Aster-owned overlapping unlit glTF cards for alpha-blend validation."""
import base64
import json
from pathlib import Path
import struct

binary = bytearray()
views, accessors, primitives = [], [], []
for layer, z in enumerate((0, 0.25)):
    positions = [(-1, 0, z), (1, 0, z), (1, 2, z), (-1, 0, z), (1, 2, z), (-1, 2, z)]
    attributes = {}
    for semantic, values in (("POSITION", positions), ("NORMAL", [(0, 0, 1)] * 6)):
        offset = len(binary)
        binary.extend(struct.pack("<18f", *(channel for vertex in values for channel in vertex)))
        views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(binary) - offset})
        accessor = {"bufferView": len(views) - 1, "componentType": 5126, "count": 6, "type": "VEC3"}
        if semantic == "POSITION":
            accessor.update(min=[-1, 0, z], max=[1, 2, z])
        accessors.append(accessor)
        attributes[semantic] = len(accessors) - 1
    primitives.append({"attributes": attributes, "material": layer})

model = {"asset": {"version": "2.0", "generator": "Aster GenerateTransparency.py"},
         "buffers": [{"byteLength": len(binary), "uri": "data:application/octet-stream;base64," +
                      base64.b64encode(binary).decode("ascii")}], "bufferViews": views, "accessors": accessors,
         "materials": [{"name": name, "pbrMetallicRoughness": {"baseColorFactor": color},
                        "alphaMode": "BLEND", "doubleSided": True, "extensions": {"KHR_materials_unlit": {}}}
                       for name, color in (("Blue back card", [0, 0.2, 1, 0.35]),
                                           ("Red front card", [1, 0.1, 0, 0.35]))],
         "extensionsUsed": ["KHR_materials_unlit"], "meshes": [{"name": "Overlapping cards", "primitives": primitives}],
         "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0}
destination = Path(__file__).resolve().parents[1] / "Examples" / "Assets" / "Transparency.gltf"
destination.write_text(json.dumps(model, indent=2) + "\n", encoding="utf-8")
