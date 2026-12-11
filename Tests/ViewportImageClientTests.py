"""Check bounded viewport image validation and exclusive PNG output."""
import base64
import faulthandler
import json
from pathlib import Path
import struct
import sys
import tempfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))


def check(condition):
    if not condition:
        raise RuntimeError("Viewport image client check failed")


def main():
    from EditorAgent import write_viewport_png

    root = Path(sys.argv[1])
    root.mkdir(parents=True, exist_ok=True)
    pixels = bytes([255, 0, 0, 255, 0, 255, 0, 255,
                    0, 0, 255, 255, 255, 255, 0, 255])
    image = {"format": "aster.viewport.image", "version": 1,
             "width": 2, "height": 2, "pixelFormat": "rgba8",
             "origin": "top-left", "encoding": "base64",
             "data": base64.b64encode(pixels).decode("ascii")}
    with tempfile.TemporaryDirectory(dir=root) as scratch:
        destination = Path(scratch) / "capture-é-中文.png"
        write_viewport_png(image, destination)
        png = destination.read_bytes()
        check(png[:8] == b"\x89PNG\r\n\x1a\n")
        offset, chunks = 8, []
        while offset < len(png):
            count = struct.unpack_from(">I", png, offset)[0]
            kind = png[offset+4:offset+8]
            data = png[offset+8:offset+8+count]
            crc = struct.unpack_from(">I", png, offset+8+count)[0]
            check(crc == zlib.crc32(kind + data))
            chunks.append((kind, data))
            offset += count + 12
        check(offset == len(png) and [kind for kind, _ in chunks] == [b"IHDR", b"IDAT", b"IEND"])
        check(struct.unpack(">IIBBBBB", chunks[0][1]) == (2, 2, 8, 6, 0, 0, 0))
        check(zlib.decompress(chunks[1][1]) == b"\0" + pixels[:8] + b"\0" + pixels[8:])
        try:
            write_viewport_png(image, destination)
        except FileExistsError:
            pass
        else:
            raise RuntimeError("Viewport image output overwrote an existing file")
        check(destination.read_bytes() == png)
        invalid = [{**image, key: value} for key, value in [
            ("width", 0), ("height", 1025), ("width", True), ("height", 1.0),
            ("version", True), ("format", "other"), ("pixelFormat", "rgb8"),
            ("origin", "bottom-left"), ("encoding", "other"), ("data", "!" * 24),
            ("data", "AA=="), ("data", "A" * 24), ("data", "é" * 24)]]
        invalid.extend([None, [], {}, {key: value for key, value in image.items() if key != "height"}])
        for index, packet in enumerate(invalid):
            path = Path(scratch) / f"invalid-{index}.png"
            try:
                write_viewport_png(packet, path)
            except ValueError:
                pass
            else:
                raise RuntimeError("Invalid viewport image was accepted: " + json.dumps(packet))
            check(not path.exists())
    print("Viewport PNG signature, CRC, RGBA orientation, validation and exclusive Unicode output passed")


if __name__ == "__main__":
    # Preserve the existing 30-second CTest deadline; capture an import/I/O stall
    # before process termination, without retrying or changing PNG assertions.
    faulthandler.dump_traceback_later(20)
    try:
        main()
    finally:
        faulthandler.cancel_dump_traceback_later()
