"""Fetch only the pinned public-API macOS MoltenVK runtime into workspace tools."""
import argparse
import hashlib
import os
from pathlib import Path
import tarfile
import tempfile
import urllib.request

VERSION = "1.4.2"
ARCHIVE_SHA256 = "f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e"
URL = f"https://github.com/KhronosGroup/MoltenVK/releases/download/v{VERSION}/MoltenVK-macos.tar"
FILES = {"libMoltenVK.dylib": "MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib",
         "LICENSE": "MoltenVK/LICENSE"}


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(65536), b""):
            result.update(chunk)
    return result.hexdigest()


def fetch(root):
    root.mkdir(parents=True, exist_ok=True)
    archive = root / "MoltenVK-macos.tar"
    if not archive.is_file() or digest(archive) != ARCHIVE_SHA256:
        descriptor, temporary = tempfile.mkstemp(prefix="download-", dir=root)
        try:
            with os.fdopen(descriptor, "wb") as output, urllib.request.urlopen(URL, timeout=120) as source:
                count = 0
                for chunk in iter(lambda: source.read(65536), b""):
                    count += len(chunk)
                    if count > 64 * 1024 * 1024:
                        raise ValueError("MoltenVK archive exceeds its download bound")
                    output.write(chunk)
            if digest(Path(temporary)) != ARCHIVE_SHA256:
                raise ValueError("MoltenVK archive checksum mismatch")
            os.replace(temporary, archive)
        finally:
            Path(temporary).unlink(missing_ok=True)
    with tarfile.open(archive, "r:") as package:
        # Never extract archive paths or symlinks. Only these two fixed regular
        # members are copied, after checking the immutable archive digest.
        for name, member in FILES.items():
            entry = package.getmember(member)
            if not entry.isfile() or entry.size > 32 * 1024 * 1024:
                raise ValueError("Unexpected MoltenVK archive member")
            data = package.extractfile(entry).read()
            destination = root / name
            if not destination.is_file() or digest(destination) != hashlib.sha256(data).hexdigest():
                descriptor, temporary = tempfile.mkstemp(prefix="member-", dir=root)
                try:
                    with os.fdopen(descriptor, "wb") as output:
                        output.write(data)
                    os.replace(temporary, destination)
                finally:
                    Path(temporary).unlink(missing_ok=True)
            destination.chmod(0o644)
    print("Verified MoltenVK", VERSION, root / "libMoltenVK.dylib")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    fetch(parser.parse_args().root.resolve())
