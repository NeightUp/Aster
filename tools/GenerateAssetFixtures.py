"""Generate Aster-owned glTF, PNG and constant HDR environment fixtures."""
import base64
import json
from pathlib import Path
import struct
import zlib

root = Path(__file__).resolve().parents[1] / "Tests" / "Fixtures"
root.mkdir(parents=True, exist_ok=True)


def chunk(kind, payload):
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(b"\x00\xff\xff\xff\xff")) + chunk(b"IEND", b"")
geometry = struct.pack("<9f6f3H", 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1, 2)
document = {
    "asset": {"version": "2.0", "generator": "Aster fixture generator"},
    "buffers": [{"byteLength": len(geometry), "uri": "data:application/octet-stream;base64," + base64.b64encode(geometry).decode()}],
    "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 36}, {"buffer": 0, "byteOffset": 36, "byteLength": 24}, {"buffer": 0, "byteOffset": 60, "byteLength": 6}],
    "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 0]}, {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC2"}, {"bufferView": 2, "componentType": 5123, "count": 3, "type": "SCALAR"}],
    "images": [{"name": "White", "uri": "data:image/png;base64," + base64.b64encode(png).decode()}],
    "textures": [{"source": 0}],
    "materials": [{"name": "Copper", "pbrMetallicRoughness": {"baseColorFactor": [0.8, 0.2, 0.1, 1], "metallicFactor": 0.7, "roughnessFactor": 0.3, "baseColorTexture": {"index": 0}}}],
    "meshes": [{"name": "Triangle", "primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}, "indices": 2, "material": 0}]}],
    "nodes": [{"name": "Root", "translation": [2, 0, 0], "children": [1]}, {"name": "Triangle", "translation": [0, 3, 0], "mesh": 0}],
    "scenes": [{"nodes": [0]}], "scene": 0,
}
(root / "Triangle.gltf").write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")
document["buffers"][0]["uri"] = "Triangle.bin"
document["images"][0]["uri"] = "White.png"
(root / "External.gltf").write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")
(root / "Triangle.bin").write_bytes(geometry)
(root / "White.png").write_bytes(png)

binary = geometry + bytes((-len(geometry)) % 4)
image_offset = len(binary)
binary += png
document["buffers"][0] = {"byteLength": len(binary)}
document["bufferViews"].append({"buffer": 0, "byteOffset": image_offset, "byteLength": len(png)})
document["images"][0] = {"name": "White", "bufferView": 3, "mimeType": "image/png"}
encoded_json = json.dumps(document, separators=(",", ":")).encode()
encoded_json += b" " * ((-len(encoded_json)) % 4)
binary += bytes((-len(binary)) % 4)
body = struct.pack("<II", len(encoded_json), 0x4E4F534A) + encoded_json
body += struct.pack("<II", len(binary), 0x004E4942) + binary
(root / "Triangle.glb").write_bytes(struct.pack("<III", 0x46546C67, 2, 12 + len(body)) + body)
example_assets = root.parents[1] / "Examples" / "Assets"
example_assets.mkdir(parents=True, exist_ok=True)
(example_assets / "Triangle.glb").write_bytes((root / "Triangle.glb").read_bytes())
studio = b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n" + bytes([128, 192, 255, 130])
(root / "Studio.hdr").write_bytes(studio)
(example_assets / "Studio.hdr").write_bytes(studio)
print(f"Generated glTF, external-buffer, GLB and HDR fixtures in {root}")
