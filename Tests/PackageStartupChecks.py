"""Shared tampered-archive startup checks for flat and application packages."""
import hashlib
import json
import stat
import zipfile


def check_startup_metadata(exporter, archive, root):
    with zipfile.ZipFile(archive) as package:
        packet = json.loads(package.read("AsterManifest.json"))
        prefix = exporter.BUNDLE_CONTENTS + "Resources/" if packet["version"] == 2 else ""
        game_path = prefix + "AsterGame.json"
        original = json.loads(package.read(game_path))
    for name in ("a" * 256, "\u00e9" * 128):
        valid = original | {"name": name}
        if exporter.game_metadata(b"\xef\xbb\xbf" + json.dumps(valid).encode()) != valid:
            raise RuntimeError("Valid UTF-8 startup metadata boundary was rejected")
    if exporter.game_metadata(json.dumps(original).encode().ljust(65536)) != original:
        raise RuntimeError("Valid metadata at the byte limit was rejected")
    invalid = [[], {}, original | {"unexpected": 1}]
    for key in original:
        invalid.append({k: v for k, v in original.items() if k != key})
    for key, values in {
        "format": ["other", None], "version": [True, 1.0, 2, "1"],
        "name": ["", 42, "a" * 257, "\u00e9" * 129, "bad\nname", "bad\u007fname", "\ud800"],
        "startScene": [None, [], "", "../Main.aster.json", "/Main.aster.json", "C:/Main.aster.json",
                       "Scenes\\Main.aster.json", "Missing.aster.json", original["startScene"].upper()]
    }.items():
        invalid.extend(original | {key: value} for value in values)
    payloads = [json.dumps(value).encode("utf-8") for value in invalid]
    payloads.extend([b" " * 65537, json.dumps(original).encode("utf-16"),
                     json.dumps(original).encode()[:-1] + b',"version":1}', b'\xff'])

    def tamper(label, data, conflict=None):
        target = root / ("Startup-" + label + ".zip")
        with zipfile.ZipFile(archive) as package, zipfile.ZipFile(target, "x") as changed:
            manifest = json.loads(package.read("AsterManifest.json"))
            for record in manifest["files"]:
                entry = package.getinfo(record["path"])
                content = data if record["path"] == game_path else package.read(entry)
                record["bytes"] = len(content)
                record["sha256"] = hashlib.sha256(content).hexdigest()
                changed.writestr(entry, content)
            if conflict:
                entry = zipfile.ZipInfo(conflict)
                entry.external_attr = (stat.S_IFREG | 0o644) << 16
                changed.writestr(entry, b"ancestor file")
                manifest["files"].append({"path": conflict, "bytes": 13,
                                          "sha256": hashlib.sha256(b"ancestor file").hexdigest(),
                                          "executable": False})
            changed.writestr(package.getinfo("AsterManifest.json"), json.dumps(manifest).encode())
        before = target.read_bytes()
        try:
            exporter.verify_package(target)
        except ValueError:
            pass
        else:
            raise RuntimeError("Invalid package startup accepted: " + label)
        if target.read_bytes() != before:
            raise RuntimeError("Verification modified a rejected archive")

    for index, data in enumerate(payloads):
        tamper(str(index), data)
    for label, conflict in (("Ancestor", prefix + "Content"),
                            ("CaseAncestor", prefix + "content")):
        tamper(label, json.dumps(original).encode(), conflict)
