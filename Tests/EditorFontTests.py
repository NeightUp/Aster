"""Check pinned editor font caching, repair and rejected-download cleanup offline."""
import argparse
import hashlib
import importlib.util
import io
from pathlib import Path
import shutil
import uuid
from unittest import mock


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    parser.add_argument("scratch", type=Path)
    args = parser.parse_args()
    module_path = Path(__file__).resolve().parents[1] / "tools" / "FetchEditorFont.py"
    specification = importlib.util.spec_from_file_location("aster_font_fetch", module_path)
    fetcher = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(fetcher)
    if args.font.stat().st_size != fetcher.SIZE or hashlib.sha256(args.font.read_bytes()).hexdigest() != fetcher.SHA256:
        raise RuntimeError("The bundled fixture differs from its pinned font")
    notice = (args.font.parent / "NotoSansCJK.txt").read_text(encoding="utf-8")
    if "2014-2021 Adobe" not in notice or "SIL OPEN FONT LICENSE Version 1.1" not in notice:
        raise RuntimeError("Bundled font notice is missing")
    root = args.scratch.resolve() / str(uuid.uuid4())
    root.mkdir(parents=True)
    cached = root / "cache"
    cached.mkdir()
    destination = cached / fetcher.NAME
    shutil.copyfile(args.font, destination)
    with mock.patch("urllib.request.urlopen", side_effect=AssertionError("Valid cache unexpectedly used networking")):
        fetcher.fetch(cached)
    with destination.open("r+b") as stream:
        stream.write(b"bad!")
    with mock.patch("urllib.request.urlopen", side_effect=lambda *a, **k: args.font.open("rb")) as download:
        fetcher.fetch(cached)
        if download.call_count != 1 or destination.read_bytes() != args.font.read_bytes():
            raise RuntimeError("Corrupt font cache was not repaired")
    for name, response in (("truncated", b"bad"), ("oversized", b"x" * (fetcher.SIZE + 1))):
        rejected = root / name
        with mock.patch("urllib.request.urlopen", return_value=io.BytesIO(response)):
            try:
                fetcher.fetch(rejected)
            except ValueError:
                pass
            else:
                raise RuntimeError("Invalid font download was accepted")
        if list(rejected.iterdir()):
            raise RuntimeError("Rejected download left a font or temporary file")
    print("Editor font pin, offline cache reuse, corrupt-cache repair and download cleanup passed")


if __name__ == "__main__":
    main()
