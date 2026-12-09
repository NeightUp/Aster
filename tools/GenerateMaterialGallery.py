"""Generate Aster-owned material spheres, a floor, and the HDRI gallery scene."""
import json
import math
from pathlib import Path
import struct

repo = Path(__file__).resolve().parents[1]
assets = repo / "Examples" / "Assets"
assets.mkdir(parents=True, exist_ok=True)
binary = bytearray()
views = []
accessors = []


def accessor(values, width, kind, component=5126, bounds=None):
    offset = len(binary)
    code = "f" if component == 5126 else "I"
    binary.extend(struct.pack("<" + code * len(values), *values))
    views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(binary) - offset})
    result = {"bufferView": len(views) - 1, "componentType": component,
              "count": len(values) // width, "type": kind}
    if bounds:
        result.update(min=bounds[0], max=bounds[1])
    accessors.append(result)
    return len(accessors) - 1


positions, normals, tangents, uvs, indices = [], [], [], [], []
latitude, longitude = 32, 64
for row in range(latitude + 1):
    theta = math.pi * row / latitude
    for column in range(longitude + 1):
        phi = 2 * math.pi * column / longitude
        normal = (math.sin(theta) * math.cos(phi), math.cos(theta), math.sin(theta) * math.sin(phi))
        positions.extend(normal)
        normals.extend(normal)
        tangents.extend((-math.sin(phi), 0, math.cos(phi), 1))
        uvs.extend((column / longitude, row / latitude))
for row in range(latitude):
    for column in range(longitude):
        a = row * (longitude + 1) + column
        b, c, d = a + 1, a + longitude + 1, a + longitude + 2
        if row > 0:
            indices.extend((a, b, c))
        if row + 1 < latitude:
            indices.extend((b, d, c))

sphere_attributes = {"POSITION": accessor(positions, 3, "VEC3", bounds=([-1, -1, -1], [1, 1, 1])),
                     "NORMAL": accessor(normals, 3, "VEC3"), "TANGENT": accessor(tangents, 4, "VEC4"),
                     "TEXCOORD_0": accessor(uvs, 2, "VEC2")}
sphere_indices = accessor(indices, 1, "SCALAR", 5125)
materials, meshes, nodes, entities = [], [], [], []
for index in range(6):
    metal = index < 3
    roughness = (0.08, 0.35, 0.85)[index % 3]
    name = f"{'Metal' if metal else 'Dielectric'} roughness {roughness}"
    color = [1, 0.71, 0.29, 1] if metal else [0.03, 0.15, 0.5, 1]
    materials.append({"name": name, "pbrMetallicRoughness": {
        "baseColorFactor": color, "metallicFactor": 1 if metal else 0, "roughnessFactor": roughness}})
    meshes.append({"name": name, "primitives": [{"attributes": sphere_attributes,
                   "indices": sphere_indices, "material": index}]})
    position = [(index % 3 - 1) * 2.5, 1.25 if metal else -1.25, 0]
    nodes.append({"name": name, "mesh": index, "translation": position})
    entities.append({"id": f"0b4d5bb5-54e8-4e7d-9e00-0000000001{index:02}", "components": {
        "Tag": {"name": name}, "Transform": {"position": position, "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
        "MeshRenderer": {"asset": "Assets/MaterialGallery.glb", "mesh": index}}})

floor_positions = [-4, 0, 2, 4, 0, 2, -4, 0, -2, 4, 0, -2]
floor_attributes = {"POSITION": accessor(floor_positions, 3, "VEC3", bounds=([-4, 0, -2], [4, 0, 2])),
                    "NORMAL": accessor([0, 1, 0] * 4, 3, "VEC3"),
                    "TANGENT": accessor([1, 0, 0, 1] * 4, 4, "VEC4"),
                    "TEXCOORD_0": accessor([0, 0, 1, 0, 0, 1, 1, 1], 2, "VEC2")}
floor_indices = accessor([0, 1, 2, 1, 3, 2], 1, "SCALAR", 5125)
materials.append({"name": "Matte floor", "pbrMetallicRoughness": {
    "baseColorFactor": [0.24, 0.24, 0.24, 1], "metallicFactor": 0, "roughnessFactor": 0.8}})
meshes.append({"name": "Floor", "primitives": [{"attributes": floor_attributes, "indices": floor_indices, "material": 6}]})
nodes.append({"name": "Floor", "mesh": 6, "translation": [0, -2.3, 0]})
entities.append({"id": "0b4d5bb5-54e8-4e7d-9e00-000000000106", "components": {
    "Tag": {"name": "Floor"}, "Transform": {"position": [0, -2.3, 0], "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
    "MeshRenderer": {"asset": "Assets/MaterialGallery.glb", "mesh": 6}}})
entities.append({"id": "0b4d5bb5-54e8-4e7d-9e00-000000000200", "components": {
    "Tag": {"name": "Poly Haven studio"},
    "Environment": {"asset": "Assets/StudioSmall09_1k.hdr", "intensity": 1, "rotation": 0}}})

document = {"asset": {"version": "2.0", "generator": "Aster material gallery fixture generator"},
            "buffers": [{"byteLength": len(binary)}], "bufferViews": views, "accessors": accessors,
            "materials": materials, "meshes": meshes, "nodes": nodes, "scenes": [{"nodes": list(range(7))}], "scene": 0}
encoded = json.dumps(document, separators=(",", ":")).encode()
encoded += b" " * (-len(encoded) % 4)
binary.extend(bytes(-len(binary) % 4))
body = struct.pack("<II", len(encoded), 0x4E4F534A) + encoded
body += struct.pack("<II", len(binary), 0x004E4942) + binary
(assets / "MaterialGallery.glb").write_bytes(struct.pack("<III", 0x46546C67, 2, 12 + len(body)) + body)
(repo / "Examples" / "MaterialGallery.aster.json").write_text(json.dumps({
    "format": "aster.scene", "version": 1, "entities": entities}, indent=2) + "\n", encoding="utf-8")
(repo / "Examples" / "MaterialGallery.asterproject").write_text(json.dumps({
    "format": "aster.project", "version": 1, "name": "Aster material gallery",
    "startScene": "MaterialGallery.aster.json"}, indent=2) + "\n", encoding="utf-8")
print("Generated material gallery geometry and project; the Poly Haven HDRI is fetched separately.")
