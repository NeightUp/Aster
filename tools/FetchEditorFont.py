"""Fetch the pinned, unmodified Noto Sans CJK editor font into workspace tools."""
import argparse
import hashlib
import os
from pathlib import Path
import tempfile
import urllib.request

VERSION = "2.004"
REVISION = "523d033d6cb47f4a80c58a35753646f5c3608a78"
NAME = "NotoSansCJKsc-Regular.otf"
SIZE = 16437364
SHA256 = "2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b"
URL = f"https://raw.githubusercontent.com/notofonts/noto-cjk/{REVISION}/Sans/OTF/SimplifiedChinese/{NAME}"


def valid(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size != SIZE:
        return False
    digest = hashlib.sha256()
    count = 0
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(65536), b""):
            count += len(chunk)
            if count > SIZE:
                return False
            digest.update(chunk)
    return count == SIZE and digest.hexdigest() == SHA256


def fetch(root):
    root.mkdir(parents=True, exist_ok=True)
    destination = root / NAME
    if destination.is_symlink() or (destination.exists() and not destination.is_file()):
        raise ValueError("Editor font cache must be a regular file")
    if not valid(destination):
        descriptor, temporary = tempfile.mkstemp(prefix="download-", dir=root)
        try:
            count = 0
            with os.fdopen(descriptor, "wb") as output, urllib.request.urlopen(URL, timeout=120) as source:
                for chunk in iter(lambda: source.read(65536), b""):
                    count += len(chunk)
                    if count > SIZE:
                        raise ValueError("Editor font exceeds its pinned download size")
                    output.write(chunk)
            if not valid(Path(temporary)):
                raise ValueError("Editor font size/checksum mismatch")
            os.replace(temporary, destination)
        finally:
            Path(temporary).unlink(missing_ok=True)
    destination.chmod(0o644)
    print("Verified Noto Sans CJK", VERSION)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    fetch(parser.parse_args().root.resolve())
