"""Send version-1 commands to an opt-in Aster editor loopback endpoint."""
import argparse
import json
import os
from pathlib import Path
import sys
import urllib.error
import urllib.parse
import urllib.request
import uuid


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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", required=True)
    parser.add_argument("--revision", help="Revision read from scene.get/editor.status")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--params", default="{}", help="JSON parameter object")
    group.add_argument("--params-file", type=Path)
    parser.add_argument("method")
    args = parser.parse_args()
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
    print(json.dumps(result, indent=2))
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError) as error:
        print(json.dumps({"ok": False, "error": str(error)}), file=sys.stderr)
        sys.exit(1)
