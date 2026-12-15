"""Build Aster's editor-only PNG/ICO/C++ resources from a bounded SVG.

No font, network, raster library or platform SDK is needed. Unsupported SVG
features fail explicitly. Generated binaries belong in the build directory.
"""
import argparse
import math
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET
import zlib

MAX_POINTS = 512
CURVE_TOLERANCE = 1 / 64  # Source units: <= 1/32 pixel at the largest 256px icon.


def flatten_cubic(a, b, c, d, points, depth=0):
    """Bounded de Casteljau subdivision, measuring controls against the chord segment."""
    def distance(point):
        delta = (d[0] - a[0], d[1] - a[1])
        length = delta[0] ** 2 + delta[1] ** 2
        t = max(0, min(1, sum((point[i] - a[i]) * delta[i] for i in range(2)) / length)) if length else 0
        return math.dist(point, tuple(a[i] + t * delta[i] for i in range(2)))
    if max(distance(b), distance(c)) <= CURVE_TOLERANCE:
        if len(points) >= MAX_POINTS:
            raise ValueError("Brand path exceeds flattened vertex limit")
        points.append(d)
        return
    if depth >= 12:
        raise ValueError("Brand curve exceeds subdivision limit")
    def midpoint(p, q):
        return tuple((p[i] + q[i]) / 2 for i in range(2))
    ab, bc, cd = midpoint(a, b), midpoint(b, c), midpoint(c, d)
    abc, bcd = midpoint(ab, bc), midpoint(bc, cd)
    middle = midpoint(abc, bcd)
    flatten_cubic(a, ab, abc, middle, points, depth + 1)
    flatten_cubic(middle, bcd, cd, d, points, depth + 1)


def path_points(data):
    # One closed contour; explicit absolute M/L/C/Z commands only. No implicit
    # repetition, holes, transforms, strokes, arcs or relative coordinate state.
    token = re.compile(r"[MLCZ]|[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?")
    tokens, end = [], 0
    for match in token.finditer(data):
        if data[end:match.start()].strip(" \t\r\n,"):
            raise ValueError("Unsupported brand path syntax")
        tokens.append(match.group())
        end = match.end()
    if data[end:].strip(" \t\r\n,") or len(tokens) > 512:
        raise ValueError("Invalid or oversized brand path")
    points, index, commands = [], 0, 0
    while index < len(tokens):
        command = tokens[index]
        index += 1
        commands += 1
        if commands > 64 or command not in ("M", "L", "C", "Z"):
            raise ValueError("Invalid brand path command")
        if command == "Z":
            if index != len(tokens) or len(points) < 3:
                raise ValueError("Brand path requires one closed contour")
            if points[-1] == points[0]:
                points.pop()
            return points
        if (command == "M") != (not points):
            raise ValueError("Brand path requires exactly one initial move")
        count = 6 if command == "C" else 2
        values = [float(value) for value in tokens[index:index + count]]
        if len(values) != count or any(not math.isfinite(v) or not 0 <= v <= 128 for v in values):
            raise ValueError("Invalid brand path coordinates")
        index += count
        coordinates = list(zip(values[::2], values[1::2]))
        if command == "C":
            flatten_cubic(points[-1], *coordinates, points)
        else:
            points.extend(coordinates)
        if len(points) > MAX_POINTS:
            raise ValueError("Brand path exceeds flattened vertex limit")
    raise ValueError("Brand path must end with Z")


def color(value):
    if not re.fullmatch(r"#[0-9a-fA-F]{6}", value):
        raise ValueError("Brand colors must be opaque #RRGGBB")
    return tuple(bytes.fromhex(value[1:])) + (255,)


def load(source):
    data = source.read_bytes()
    if len(data) > 16384 or b"<!" in data:
        raise ValueError("Brand SVG exceeds limits or contains declarations")
    root = ET.fromstring(data)
    if root.tag != "{http://www.w3.org/2000/svg}svg" or root.attrib != {"viewBox": "0 0 128 128"}:
        raise ValueError("Brand SVG requires a 128-square viewBox and no root transforms")
    background, polygons = None, []
    for element in root:
        tag = element.tag.removeprefix("{http://www.w3.org/2000/svg}")
        if tag in ("title", "desc"):
            continue
        if len(element):
            raise ValueError("Nested brand SVG elements are unsupported")
        if tag == "rect" and background is None and not polygons:
            if set(element.attrib) != {"x", "y", "width", "height", "rx", "fill"}:
                raise ValueError("Unsupported brand background attributes")
            if any(float(element.attrib[key]) != expected for key, expected in
                   (("x", 0), ("y", 0), ("width", 128), ("height", 128))):
                raise ValueError("Brand background must cover the viewBox")
            radius = float(element.attrib["rx"])
            if not math.isfinite(radius) or not 0 <= radius <= 64:
                raise ValueError("Invalid brand corner radius")
            background = color(element.attrib["fill"]), radius
        elif (tag == "polygon" and set(element.attrib) == {"points", "fill"}
              or tag == "path" and set(element.attrib) == {"d", "fill"}):
            if tag == "path":
                points = path_points(element.attrib["d"])
            else:
                numbers = [float(value) for value in re.split(r"[\s,]+", element.attrib["points"].strip())]
                if not 6 <= len(numbers) <= 64 or len(numbers) % 2 or any(not math.isfinite(v) or not 0 <= v <= 128 for v in numbers):
                    raise ValueError("Brand polygon exceeds vertex/coordinate limits")
                points = list(zip(numbers[::2], numbers[1::2]))
            def cross(a, b, c):
                return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            def touches(a, b, c):
                return cross(a, b, c) == 0 and all(min(a[i], b[i]) <= c[i] <= max(a[i], b[i]) for i in range(2))
            edges = list(zip(points, points[1:] + points[:1]))
            for index, (a, b) in enumerate(edges):
                if math.dist(a, b) < .001:
                    raise ValueError("Degenerate brand edge")
                for other, (c, d) in enumerate(edges):
                    if other <= index or other == index + 1 or (index == 0 and other == len(edges) - 1):
                        continue
                    if (cross(a, b, c) * cross(a, b, d) < 0 and cross(c, d, a) * cross(c, d, b) < 0
                            or touches(a, b, c) or touches(a, b, d) or touches(c, d, a) or touches(c, d, b)):
                        raise ValueError("Self-intersecting brand polygon")
            area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1]))
            if area == 0:
                raise ValueError("Degenerate brand polygon")
            if area < 0:
                points.reverse()
            polygons.append((points, color(element.attrib["fill"])))
            if len(polygons) > 8:
                raise ValueError("Too many brand polygons")
        else:
            raise ValueError("Unsupported SVG feature: " + tag)
    if background is None or not polygons:
        raise ValueError("Brand SVG requires a background and polygons")
    return background, polygons


def raster(brand, size):
    background, polygons = brand
    samples = 4
    width = size * samples
    scale = width / 128
    image = bytearray(width * width * 4)

    def fill(y, left, right, rgba):
        first = max(0, math.ceil(left * scale - .5))
        last = min(width, math.ceil(right * scale - .5))
        if last > first:
            offset = (y * width + first) * 4
            image[offset:offset + (last - first) * 4] = bytes(rgba) * (last - first)

    rgba, radius = background
    for y in range(width):
        coordinate = (y + .5) / scale
        dy = max(radius - coordinate, coordinate - (128 - radius), 0)
        inset = radius - math.sqrt(max(0, radius * radius - dy * dy)) if dy else 0
        fill(y, inset, 128 - inset, rgba)
    for points, rgba in polygons:
        for y in range(width):
            coordinate = (y + .5) / scale
            crossings = []
            for a, b in zip(points, points[1:] + points[:1]):
                if min(a[1], b[1]) <= coordinate < max(a[1], b[1]):
                    crossings.append(a[0] + (coordinate - a[1]) * (b[0] - a[0]) / (b[1] - a[1]))
            crossings.sort()
            for first, last in zip(crossings[::2], crossings[1::2]):
                fill(y, first, last, rgba)
    result = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            total = [0, 0, 0]
            covered = 0
            for sy in range(samples):
                for sx in range(samples):
                    offset = ((y * samples + sy) * width + x * samples + sx) * 4
                    if image[offset + 3]:
                        covered += 1
                        for channel in range(3):
                            total[channel] += image[offset + channel]
            offset = (y * size + x) * 4
            if covered:
                result[offset:offset + 4] = bytes([round(v / covered) for v in total] + [round(255 * covered / (samples * samples))])
    return bytes(result)


def png(size, pixels):
    def chunk(kind, payload):
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))
    rows = b"".join(b"\0" + pixels[y * size * 4:(y + 1) * size * 4] for y in range(size))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def generate(source, destination):
    brand = load(source)
    sizes = (16, 20, 24, 32, 40, 48, 64, 128, 256)
    pixels = {size: raster(brand, size) for size in sizes}
    images = {size: png(size, pixels[size]) for size in sizes}
    offset = 6 + 16 * len(sizes)
    directory = bytearray(struct.pack("<HHH", 0, 1, len(sizes)))
    for size in sizes:
        directory += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(images[size]), offset)
        offset += len(images[size])
    icon = bytes(directory) + b"".join(images.values())
    def cpp_float(value):
        text = format(value, ".9g")
        return text + ("f" if "." in text or "e" in text else ".0f")
    def packed(rgba):
        return sum(value << (index * 8) for index, value in enumerate(rgba))
    header = ["// Generated from Editor/Resources/Branding/AsterMark.svg. Do not edit.",
              "#pragma once", "#include <array>", "#include <cstddef>", "#include <cstdint>", "#include <span>",
              "namespace Aster::Branding {", "struct Point { float X, Y; };",
              "struct Shape { std::span<const Point> Points; uint32_t Color; };",
              f"inline constexpr uint32_t Background = 0x{packed(brand[0][0]):08x};",
              f"inline constexpr float Radius = {cpp_float(brand[0][1])};"]
    header.append(f"inline constexpr std::size_t MaxPoints = {max(len(points) for points, _ in brand[1])};")
    for index, (points, rgba) in enumerate(brand[1]):
        header.append(f"inline constexpr std::array<Point, {len(points)}> Polygon{index} = {{{{")
        header.extend("{" + cpp_float(x) + "," + cpp_float(y) + "}," for x, y in points)
        header.append("}};")
    header.append(f"inline constexpr std::array<Shape, {len(brand[1])}> Shapes = {{{{")
    header.extend(f"{{Polygon{index}, 0x{packed(rgba):08x}}}," for index, (_, rgba) in enumerate(brand[1]))
    header.append("}};")
    header.append("inline constexpr int IconSize = 64;")
    header.append(f"inline constexpr std::array<unsigned char, {len(pixels[64])}> IconPixels = {{{{")
    for offset in range(0, len(pixels[64]), 32):
        header.append(",".join(str(v) for v in pixels[64][offset:offset + 32]) + ",")
    header.extend(("}};", "}"))
    destination.mkdir(parents=True, exist_ok=True)
    (destination / "AsterEditor.ico").write_bytes(icon)
    (destination / "AsterMark.png").write_bytes(images[256])
    (destination / "AsterBranding.generated.h").write_text("\n".join(header) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    arguments = parser.parse_args()
    generate(arguments.source, arguments.destination)


if __name__ == "__main__":
    main()
