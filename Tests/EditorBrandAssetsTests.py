"""Check the editor-only vector resource pipeline without a native display."""
import argparse
import math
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
        def fixture(shape):
            return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128">'
                    '<rect x="0" y="0" width="128" height="128" rx="22" fill="#101C27"/>'
                    + shape + '</svg>')
        def path(data):
            return fixture(f'<path d="{data}" fill="#70B5EE"/>')
        # Rejection fixtures are independent of the current artwork. A palette or
        # geometry revision must not silently turn a malformed fixture into valid SVG.
        malformed = [original.replace('viewBox="0 0 128 128"', 'viewBox="0 0 256 256"'),
                     fixture('<polygon points="0,0 10,0 10,10" fill="url(https://example.invalid)"/>'),
                     fixture('<polygon points="nan,0 10,0 10,10" fill="#123456"/>'),
                     fixture('<polygon points="0,0 100,100 0,100 100,0 110,50" fill="#123456"/>'),
                     fixture('<polygon points="1,1 1,1 2,2" fill="#123456"/>'),
                     fixture('<path d="M 1 1 L 20 1 L 20 20 Z" fill="#123456" stroke="#ffffff"/>'),
                     "<!DOCTYPE svg>" + original, "x" * 16385]
        malformed.extend(path(data) for data in (
            "M 1 1 L 20 1 L 20 20",  # Must close.
            "m 1 1 L 20 1 L 20 20 Z", "M 1 1 Q 2 2 20 20 Z",
            "M 1 1 A 2 2 0 0 0 20 20 Z", "M 1 1 L 20 1 M 20 20 Z",
            "M 1 1 L 20 1 L 20 20 Z L 1 1", "M 1 1 C 2 2 3 3 Z",
            "M 1 1 L 20 1 L 1e999 20 Z", "M 1 1 C 2 2 3 3 129 20 Z",
            "M 1 1 L 20 20 L 1 20 L 20 1 Z",
            "M 1 1 L 20 1 L 20 20 Z Z",
            "M 1 1 " + "L 20 20 " * 64 + "Z",
            "M 1 1 " + "C 1 127 127 1 127 127 " * 20 + "Z"))
        for index, text in enumerate(malformed):
            source = root / f"bad-{index}.svg"
            source.write_text(text, encoding="utf-8")
            try:
                Branding.generate(source, root / f"bad-{index}")
            except (ValueError, SyntaxError):
                assert not (root / f"bad-{index}").exists()
            else:
                raise RuntimeError("Malformed branding was accepted")
        # A known cubic's flattened contour stays within the source-space error
        # budget, including curve direction reversals with collinear controls.
        points = [(0, 0)]
        Branding.flatten_cubic((0, 0), (0, 100), (100, 100), (100, 0), points)
        assert 32 < len(points) <= Branding.MAX_POINTS
        def segment_distance(p, a, b):
            dx, dy = b[0] - a[0], b[1] - a[1]
            length = dx * dx + dy * dy
            t = max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / length)) if length else 0
            return math.dist(p, (a[0] + t * dx, a[1] + t * dy))
        for sample in range(1001):
            t = sample / 1000
            p = (300 * (1 - t) * t * t + 100 * t ** 3, 300 * (1 - t) * t)
            assert min(segment_distance(p, a, b) for a, b in zip(points, points[1:])) <= Branding.CURVE_TOLERANCE
        reversal = [(20, 20)]
        Branding.flatten_cubic((20, 20), (100, 20), (100, 20), (30, 20), reversal)
        assert max(p[0] for p in reversal) > 80
        for destination, depth in (([(0, 0)] * Branding.MAX_POINTS, 0), ([(0, 0)], 12)):
            try:
                Branding.flatten_cubic((0, 0), (0, 100), (100, 100), (100, 0), destination, depth)
            except ValueError:
                pass
            else:
                raise RuntimeError("Curve work bound was not enforced")
        valid = root / "valid.svg"
        valid.write_text(path("M 1 1 L 20 1 C 30 1 30 20 20 20 L 1 20 Z"), encoding="utf-8")
        assert len(Branding.load(valid)[1][0][0]) > 32
    print("Deterministic PNG/ICO resources and rejected SVG inputs passed")


if __name__ == "__main__":
    main()
