"""Check the editor-only vector resource pipeline without a native display."""
import argparse
from pathlib import Path
import struct
import sys
import tempfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import GenerateEditorBranding as Branding


def decode(data):
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    offset, compressed, dimensions = 8, bytearray(), None
    while offset < len(data):
        length = struct.unpack_from(">I", data, offset)[0]
        kind, payload = data[offset + 4:offset + 8], data[offset + 8:offset + 8 + length]
        assert zlib.crc32(kind + payload) == struct.unpack_from(">I", data, offset + 8 + length)[0]
        if kind == b"IHDR":
            width, height, depth, color, compression, filtering, interlace = struct.unpack(">IIBBBBB", payload)
            assert (depth, color, compression, filtering, interlace) == (8, 6, 0, 0, 0)
            dimensions = width, height
        elif kind == b"IDAT":
            compressed += payload
        offset += 12 + length
    assert offset == len(data) and dimensions is not None
    rows = zlib.decompress(compressed)
    width, height = dimensions
    assert len(rows) == height * (width * 4 + 1)
    assert all(rows[y * (width * 4 + 1)] == 0 for y in range(height))
    return dimensions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("scratch", type=Path)
    args = parser.parse_args()
    args.scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.scratch, prefix="brand-") as directory:
        root = Path(directory)
        Branding.generate(args.source, root / "first")
        Branding.generate(args.source, root / "second")
        for name in ("AsterEditor.ico", "AsterMark.png", "AsterBranding.generated.h"):
            assert (root / "first" / name).read_bytes() == (root / "second" / name).read_bytes()
        assert decode((root / "first/AsterMark.png").read_bytes()) == (256, 256)
        icon = (root / "first/AsterEditor.ico").read_bytes()
        assert struct.unpack_from("<HHH", icon) == (0, 1, 9)
        end = 6 + 9 * 16
        for index, size in enumerate((16, 20, 24, 32, 40, 48, 64, 128, 256)):
            width, height, colors, reserved, planes, bits, length, offset = struct.unpack_from("<BBBBHHII", icon, 6 + index * 16)
            assert (width, height, colors, reserved, planes, bits) == (size % 256, size % 256, 0, 0, 1, 32)
            assert offset == end and decode(icon[offset:offset + length]) == (size, size)
            end += length
        assert end == len(icon)
        original = args.source.read_text(encoding="utf-8")
        malformed = (original.replace('viewBox="0 0 128 128"', 'viewBox="0 0 256 256"'),
                     original.replace('fill="#70aee8"', 'fill="url(https://example.invalid)"'),
                     original.replace("100,6", "nan,6"),
                     original.replace("10,112 48,20 62,20 28,112", "0,0 100,100 0,100 100,0 110,50"),
                     original.replace("10,112 48,20 62,20 28,112", "1,1 1,1 2,2"),
                     original.replace("<polygon", "<path", 1),
                     "<!DOCTYPE svg>" + original, "x" * 16385)
        for index, text in enumerate(malformed):
            source = root / f"bad-{index}.svg"
            source.write_text(text, encoding="utf-8")
            try:
                Branding.generate(source, root / f"bad-{index}")
            except (ValueError, SyntaxError):
                assert not (root / f"bad-{index}").exists()
            else:
                raise RuntimeError("Malformed branding was accepted")
    print("Deterministic PNG/ICO resources and rejected SVG inputs passed")


if __name__ == "__main__":
    main()
