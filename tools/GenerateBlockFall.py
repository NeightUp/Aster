"""Generate Aster-owned BlockFall geometry and authored project files."""
import base64
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1] / "Examples"
binary, views, accessors, meshes = bytearray(), [], [], []


def accessor(values, width, kind, bounds=None):
    offset = len(binary)
    binary.extend(struct.pack("<" + "f" * len(values), *values))
    views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(binary) - offset})
    item = {"bufferView": len(views) - 1, "componentType": 5126,
            "count": len(values) // width, "type": kind}
    if bounds:
        item.update(min=bounds[0], max=bounds[1])
    accessors.append(item)
    return len(accessors) - 1


def primitive(vertices, normals, material):
    points = list(zip(*[iter(vertices)] * 3))
    bounds = ([min(p[i] for p in points) for i in range(3)],
              [max(p[i] for p in points) for i in range(3)])
    return {"attributes": {"POSITION": accessor(vertices, 3, "VEC3", bounds),
                           "NORMAL": accessor(normals, 3, "VEC3")}, "material": material}


def rectangle(vertices, x, y, width, height, z=0):
    for point in ((x, y, z), (x + width, y, z), (x + width, y + height, z),
                  (x, y, z), (x + width, y + height, z), (x, y + height, z)):
        vertices.extend(point)


colors = ((0.02, 0.8, 1), (0.1, 0.2, 1), (1, 0.35, 0.02), (1, 0.8, 0.02),
          (0.1, 0.9, 0.25), (0.6, 0.08, 1), (1, 0.05, 0.15))
materials = [{"name": "Block " + str(i), "pbrMetallicRoughness": {
    "baseColorFactor": [*color, 1], "metallicFactor": 0.05, "roughnessFactor": 0.35}}
    for i, color in enumerate(colors)]
for name, color in (("Ghost", [0.3, 0.65, 1, 0.25]), ("Board", [0.012, 0.02, 0.04, 1]),
                    ("Grid", [0.025, 0.04, 0.065, 1]), ("Frame", [0.12, 0.18, 0.25, 1]),
                    ("Text", [0.8, 0.9, 1, 1])):
    materials.append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": color},
                      "extensions": {"KHR_materials_unlit": {}},
                      **({"alphaMode": "BLEND"} if color[3] < 1 else {})})

vertices, normals = [], []
for normal, tangent, bitangent in (((1, 0, 0), (0, 1, 0), (0, 0, 1)),
                                  ((-1, 0, 0), (0, 0, 1), (0, 1, 0)),
                                  ((0, 1, 0), (0, 0, 1), (1, 0, 0)),
                                  ((0, -1, 0), (1, 0, 0), (0, 0, 1)),
                                  ((0, 0, 1), (1, 0, 0), (0, 1, 0)),
                                  ((0, 0, -1), (0, 1, 0), (1, 0, 0))):
    for u, v in ((-1, -1), (1, -1), (1, 1), (-1, -1), (1, 1), (-1, 1)):
        vertices.extend(0.46 * (normal[i] + u * tangent[i] + v * bitangent[i]) for i in range(3))
        normals.extend(normal)
for index in range(8):
    meshes.append({"name": "Block " + str(index), "primitives": [primitive(vertices, normals, index)]})
board, grid = [], []
rectangle(board, -5, -10, 10, 20, -0.55)
for x in range(11):
    rectangle(grid, x - 5 - 0.0225, -10, 0.045, 20, -0.54)
for y in range(21):
    rectangle(grid, -5, y - 10 - 0.0225, 10, 0.045, -0.54)
meshes.append({"name": "Board", "primitives": [primitive(board, [0, 0, 1] * (len(board) // 3), 8),
                                                 primitive(grid, [0, 0, 1] * (len(grid) // 3), 9)]})
frame = []
for values in ((-5.25, -10.25, 0.25, 20.5), (5, -10.25, 0.25, 20.5),
               (-5, -10.25, 10, 0.25), (-5, 10, 10, 0.25)):
    rectangle(frame, *values)
meshes.append({"name": "Frame", "primitives": [primitive(frame, [0, 0, 1] * (len(frame) // 3), 10)]})

# Hand-authored 3x5 geometric lettering, with no font/library dependency.
glyphs = dict(zip("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", (
    "111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
    "111100111001111", "111100111101111", "111001010010010", "111101111101111", "111101111001111",
    "010101111101101", "110101110101110", "111100100100111", "110101101101110", "111100110100111",
    "111100110100100", "111100101101111", "101101111101101", "111010010010111", "001001001101111",
    "101101110101101", "100100100100111", "101111111101101", "101111111111101", "111101101101111",
    "111101111100100", "111101101111001", "110101110101101", "111100111001111", "111010010010010",
    "101101101101111", "101101101101010", "101101111111101", "101101010101101", "101101010010010",
    "111001010100111")))
labels = [*"0123456789", "BLOCKFALL", "SCORE", "LINES", "NEXT", "PAUSED", "GAME OVER",
          "ARROWS MOVE", "UP ROTATE", "SPACE DROP", "P PAUSE", "R RESTART"]
assert len(glyphs) == 36 and all(len(mask) == 15 for mask in glyphs.values())
for text in labels:
    vertices = []
    for column, character in enumerate(text):
        for pixel, on in enumerate(glyphs.get(character, "0" * 15)):
            if on == "1":
                rectangle(vertices, (column * 4 + pixel % 3) * 0.12, (4 - pixel // 3) * 0.12, 0.105, 0.105)
    meshes.append({"name": text, "primitives": [primitive(vertices, [0, 0, 1] * (len(vertices) // 3), 11)]})
panel, inset = [], []
rectangle(panel, -3.4, -0.35, 6.8, 1.5)
rectangle(inset, -3.33, -0.28, 6.66, 1.36, 0.005)
meshes.append({"name": "Status panel", "primitives": [primitive(panel, [0, 0, 1] * (len(panel) // 3), 10),
                                                       primitive(inset, [0, 0, 1] * (len(inset) // 3), 8)]})
gltf = {"asset": {"version": "2.0", "generator": "Aster BlockFall generator"},
        "extensionsUsed": ["KHR_materials_unlit"], "materials": materials, "meshes": meshes,
        "buffers": [{"byteLength": len(binary), "uri": "data:application/octet-stream;base64," +
                     base64.b64encode(binary).decode("ascii")}], "bufferViews": views, "accessors": accessors,
        "nodes": [{"mesh": i} for i in range(len(meshes))],
        "scenes": [{"nodes": list(range(len(meshes)))}], "scene": 0}
(ROOT / "Assets/BlockFall.gltf").write_text(json.dumps(gltf, separators=(",", ":")) + "\n", encoding="utf-8")


def uuid(number):
    return "0b4d5bb5-54e8-4e7d-9e00-" + f"{number:012x}"


def entity(number, name, position=(0, 0, 0), mesh=None, scale=1):
    components = {"Tag": {"name": name}, "Transform": {"position": list(position),
                  "rotation": [1, 0, 0, 0], "scale": [scale] * 3}}
    if mesh is not None:
        components["MeshRenderer"] = {"asset": "Assets/BlockFall.gltf", "mesh": mesh}
    return {"id": uuid(number), "components": components}


entities = [entity(0x1000, "BlockFall seed=1907"), entity(0x1001, "Game camera", (2, 0.5, 32)),
            entity(0x1002, "Rendering"), entity(0x1003, "Board", mesh=8), entity(0x1004, "Frame", mesh=9),
            entity(0x1005, "Title", (-3.15, 11, 0), 20, 1.5)]
entities[0]["components"]["Script"] = {"asset": "Scripts/BlockFall.lua"}
entities[0]["components"]["AudioSource"] = {"asset": "Assets/Tone.wav", "volume": 0.035,
                                            "loop": False, "spatial": False, "autoPlay": False}
entities[1]["components"]["Camera"] = {"verticalFov": 0.82, "near": 0.1, "far": 100}
entities[2]["components"]["DirectionalLight"] = {"color": [1, 1, 1], "intensity": 4}
entities[2]["components"]["Transform"]["rotation"] = [0.95125124, -0.16773126, 0.254887, 0.04494346]
entities[2]["components"]["RenderSettings"] = {"exposure": 0, "shadows": False,
    "ambientOcclusion": {"enabled": False, "radius": 0.5, "bias": 0.02, "strength": 1}}
for index, (mesh, y) in enumerate(((21, 8.5), (22, 5.5), (23, 2), (26, -4), (27, -5),
                                 (28, -6), (29, -7), (30, -8))):
    entities.append(entity(0x1020 + index, labels[mesh - 10], (7, y, 0), mesh, 0.9))
for base, count, y in ((0x1100, 6, 7.1), (0x1110, 3, 4.1)):
    for digit in range(count):
        entities.append(entity(base + digit, "Counter digit", (7 + digit * 0.55, y, 0), 10))
entities.append(entity(0x1120, "Game status", (-3, 0, 2), scale=1.4))
entities.append(entity(0x1121, "Status backdrop", (0, 0, 1.9)))
project = {"format": "aster.project", "version": 1, "name": "BlockFall", "startScene": "BlockFall.aster.json"}
recipe = {"format": "aster.export", "version": 1, "scenes": [],
          "assets": ["Assets/BlockFall.gltf", "Assets/Tone.wav", "Scripts/BlockFall.lua", "Assets/README.md"]}
for name, data in (("BlockFall.aster.json", {"format": "aster.scene", "version": 1, "entities": entities}),
                   ("BlockFall.asterproject", project), ("BlockFall.asterexport", recipe)):
    (ROOT / name).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
print("Generated BlockFall geometry, counters, controls and project.")
