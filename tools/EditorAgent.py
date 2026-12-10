"""Send version-1 commands to an opt-in Aster editor loopback endpoint."""
import argparse
import base64
import json
import os
from pathlib import Path
import sys
import struct
import urllib.error
import urllib.parse
import urllib.request
import uuid
import zlib


class NoRedirects(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Duplicate JSON key: " + key)
        result[key] = value
    return result


def request_command(url, token, method, parameters=None, timeout=10):
    parsed = urllib.parse.urlsplit(url)
    if (parsed.scheme != "http" or parsed.hostname != "127.0.0.1"
            or parsed.username is not None or parsed.password is not None
            or parsed.path != "/v1/command" or parsed.query or parsed.fragment
            or parsed.port is None):
        raise ValueError("Expected http://127.0.0.1:PORT/v1/command")
    if len(token) != 64 or any(c not in "0123456789abcdefABCDEF" for c in token):
        raise ValueError("ASTER_AGENT_TOKEN must contain 64 random hexadecimal digits")
    request_id = str(uuid.uuid4())
    packet = {"version": 1, "id": request_id, "method": method,
              "params": {} if parameters is None else parameters}
    body = json.dumps(packet, allow_nan=False).encode("utf-8")
    if len(body) > 16 * 1024 * 1024:
        raise ValueError("Agent request exceeds 16 MiB")
    request = urllib.request.Request(url, data=body, headers={
        "Authorization": "Bearer " + token, "Content-Type": "application/json"})
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirects())
    try:
        response = opener.open(request, timeout=timeout)
    except urllib.error.HTTPError as error:
        response = error
    with response:
        data = response.read(17 * 1024 * 1024 + 1)
        if len(data) > 17 * 1024 * 1024:
            raise ValueError("Agent response exceeds 17 MiB")
        result = json.loads(data, object_pairs_hook=unique_object)
        if (not isinstance(result, dict) or result.get("version") != 1
                or not isinstance(result.get("ok"), bool)):
            raise ValueError("Invalid agent response")
        if response.status == 200 and result.get("id") != request_id:
            raise ValueError("Agent response ID does not match")
        return result


def write_viewport_png(image, destination):
    """Validate an agent image and create a PNG exclusively at a caller-owned path."""
    if (not isinstance(image, dict) or image.get("format") != "aster.viewport.image"
            or type(image.get("version")) is not int or image["version"] != 1
            or image.get("pixelFormat") != "rgba8" or image.get("origin") != "top-left"
            or image.get("encoding") != "base64" or not isinstance(image.get("data"), str)):
        raise ValueError("Expected a version-1 RGBA8 viewport image")
    width, height = image.get("width"), image.get("height")
    if (type(width) is not int or type(height) is not int
            or not 1 <= width <= 1024 or not 1 <= height <= 1024):
        raise ValueError("Viewport image dimensions must be integers in [1,1024]")
    expected = width * height * 4
    if len(image["data"]) != (expected + 2) // 3 * 4:
        raise ValueError("Viewport image encoded byte count does not match dimensions")
    pixels = base64.b64decode(image["data"], validate=True)
    if len(pixels) != expected:
        raise ValueError("Viewport image pixel byte count does not match dimensions")

    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data)))

    stride = width * 4
    rows = b"".join(b"\0" + pixels[y*stride:(y+1)*stride] for y in range(height))
    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    with Path(destination).open("xb") as output:
        output.write(png)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", required=True)
    parser.add_argument("--revision", help="Revision read from scene.get/editor.status")
    parser.add_argument("--capture-output", type=Path,
                        help="Create a PNG from viewport.capture; refuse an existing file")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--params", default="{}", help="JSON parameter object")
    group.add_argument("--params-file", type=Path)
    parser.add_argument("method")
    args = parser.parse_args()
    if args.capture_output is not None and args.method != "viewport.capture":
        parser.error("--capture-output requires viewport.capture")
    if args.params_file:
        with args.params_file.open("rb") as source:
            text = source.read(16 * 1024 * 1024 + 1)
    else:
        text = args.params.encode("utf-8")
    if len(text) > 16 * 1024 * 1024:
        raise ValueError("Parameters exceed 16 MiB")
    parameters = json.loads(text, object_pairs_hook=unique_object)
    if not isinstance(parameters, dict):
        raise ValueError("Parameters must be an object")
    if args.revision:
        if "expectedRevision" in parameters and parameters["expectedRevision"] != args.revision:
            raise ValueError("Conflicting revision arguments")
        parameters["expectedRevision"] = args.revision
    result = request_command(args.url, os.environ.get("ASTER_AGENT_TOKEN", ""),
                             args.method, parameters)
    if args.capture_output is not None and result["ok"]:
        write_viewport_png(result["result"], args.capture_output)
        result["result"].pop("data")
        result["result"]["output"] = str(args.capture_output)
    print(json.dumps(result, indent=2))
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError) as error:
        print(json.dumps({"ok": False, "error": str(error)}), file=sys.stderr)
        sys.exit(1)
