"""Export an explicit validated Aster project into a new standalone game ZIP."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import unicodedata
import uuid
import zipfile

MAX_BYTES = 1024 * 1024 * 1024
MAX_FILES = 16384


def path_key(name):
    return unicodedata.normalize("NFC", name).casefold()


def relative_path(name):
    if not isinstance(name, str) or not name or len(name.encode("utf-8")) > 4096:
        raise ValueError("Invalid package path")
    path = PurePosixPath(name)
    if not path.parts or path.is_absolute() or str(path) != name or any(part in (".", "..") for part in path.parts):
        raise ValueError("Package path must be normalized and relative")
    if any(c in name for c in '\\:<>"|?*') or any(ord(c) < 32 or ord(c) == 127 for c in name):
        raise ValueError("Package path contains nonportable characters")
    for part in path.parts:
        base = part.split(".", 1)[0].rstrip(" ").upper()
        if part.endswith((".", " ")) or base in {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"} or re.fullmatch(r"(?:COM|LPT)[1-9¹²³]", base):
            raise ValueError("Reserved package path")
    return Path(*path.parts)


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Duplicate JSON key: " + key)
        result[key] = value
    return result


def reject_constant(value):
    raise ValueError("Nonfinite JSON: " + value)


def read_json(data):
    return json.loads(data, object_pairs_hook=unique_object, parse_constant=reject_constant)


def engine_request(tool, arguments):
    result = subprocess.run([str(tool), *map(str, arguments)],
                            capture_output=True, timeout=120)
    if result.returncode:
        raise RuntimeError("Engine export validation failed: " + result.stderr.decode("utf-8", errors="replace"))
    if len(result.stdout) > 2 * 1024 * 1024:
        raise ValueError("Export plan exceeds response limit")
    return read_json(result.stdout)


def engine_plan(tool, project, recipe):
    plan = engine_request(tool, ["export-plan", project, recipe])
    if plan.get("format") != "aster.export.plan" or type(plan.get("version")) is not int or plan["version"] != 1:
        raise ValueError("Invalid engine export plan")
    if not isinstance(plan.get("files"), list) or not 1 <= len(plan["files"]) <= 8192:
        raise ValueError("Invalid engine export file list")
    for name in plan["files"]:
        relative_path(name)
    return plan


def runtime_metadata(data, runtime):
    if len(data) > 65536:
        raise ValueError("Runtime SDK metadata exceeds limit")
    info = read_json(data)
    if not isinstance(info, dict) or info.get("format") != "aster.runtime" or type(info.get("version")) is not int or info["version"] != 1 or type(info.get("gameFormatVersion")) is not int or info["gameFormatVersion"] != 1 or info.get("runtime") != runtime or not isinstance(info.get("runtimeSHA256"), str) or not re.fullmatch("[0-9a-f]{64}", info["runtimeSHA256"]):
        raise ValueError("Runtime SDK does not support this game package format")
    if info.get("toolchain") == "MinGW" and info.get("staticMinGWRuntime") is not True:
        raise ValueError("Game export requires static MinGW compiler runtimes")
    if info.get("toolchain") == "MSVC" and info.get("staticMSVCRuntime") is not True:
        raise ValueError("Game export requires static MSVC compiler runtimes")
    libraries = info.get("nativeLibraries", [])
    if not isinstance(libraries, list) or len(libraries) > 32:
        raise ValueError("Invalid native library manifest")
    names = {path_key(name) for name in (runtime, "AsterGame.json", "AsterRuntimeInfo.json", "AsterManifest.json", "Content", "notices")}
    for library in libraries:
        if not isinstance(library, dict) or set(library) != {"path", "sha256"}:
            raise ValueError("Invalid native library record")
        name = library["path"]
        if len(relative_path(name).parts) != 1 or path_key(name) in names or not isinstance(library["sha256"], str) or not re.fullmatch("[0-9a-f]{64}", library["sha256"]):
            raise ValueError("Invalid native library name or hash")
        names.add(path_key(name))
    if info.get("platform") == "Darwin" and not any(library["path"] == "libMoltenVK.dylib" for library in libraries):
        raise ValueError("macOS game export requires the bundled MoltenVK runtime")
    return info


def verify_package(archive):
    with zipfile.ZipFile(archive) as package:
        entries = package.infolist()
        if len(entries) > MAX_FILES or sum(entry.file_size for entry in entries) > MAX_BYTES:
            raise ValueError("Package exceeds file/payload limits")
        names = {}
        for entry in entries:
            relative_path(entry.filename)
            mode = stat.S_IFMT(entry.external_attr >> 16)
            if entry.is_dir() or mode not in (0, stat.S_IFREG) or ((entry.external_attr >> 16) & 0o7000) or path_key(entry.filename) in names:
                raise ValueError("Package contains duplicate/nonregular entries or special permission bits")
            names[path_key(entry.filename)] = entry
        manifest_entry = package.getinfo("AsterManifest.json")
        if manifest_entry.file_size > 4 * 1024 * 1024:
            raise ValueError("Package manifest exceeds limit")
        if ((manifest_entry.external_attr >> 16) & 0o7777) != 0o644:
            raise ValueError("Invalid package manifest permissions")
        manifest = read_json(package.read(manifest_entry))
        if not isinstance(manifest, dict) or set(manifest) != {"format", "version", "runtime", "files"} or manifest["format"] != "aster.package" or type(manifest["version"]) is not int or manifest["version"] != 1 or not isinstance(manifest["files"], list):
            raise ValueError("Invalid package manifest")
        runtime = manifest["runtime"]
        relative_path(runtime)
        expected = {"AsterManifest.json"}
        hashes = {}
        for record in manifest["files"]:
            if not isinstance(record, dict) or set(record) != {"path", "bytes", "sha256", "executable"}:
                raise ValueError("Invalid package file record")
            name = record["path"]
            relative_path(name)
            if name in expected or type(record["bytes"]) is not int or record["bytes"] < 0 or type(record["executable"]) is not bool or record["executable"] != (name == runtime) or not isinstance(record["sha256"], str) or not re.fullmatch("[0-9a-f]{64}", record["sha256"]):
                raise ValueError("Invalid package file metadata")
            expected.add(name)
            entry = package.getinfo(name)
            if entry.file_size != record["bytes"] or ((entry.external_attr >> 16) & 0o7777) != (0o755 if record["executable"] else 0o644):
                raise ValueError("Package file size mismatch: " + name)
            digest = hashlib.sha256()
            with package.open(entry) as stream:
                for chunk in iter(lambda: stream.read(65536), b""):
                    digest.update(chunk)
            if digest.hexdigest() != record["sha256"]:
                raise ValueError("Package hash mismatch: " + name)
            hashes[name] = record["sha256"]
        if expected != {entry.filename for entry in entries} or runtime not in expected or "AsterGame.json" not in expected or "AsterRuntimeInfo.json" not in expected:
            raise ValueError("Package contents do not match manifest")
        if package.getinfo("AsterRuntimeInfo.json").file_size > 65536:
            raise ValueError("Runtime SDK metadata exceeds limit")
        info = runtime_metadata(package.read("AsterRuntimeInfo.json"), runtime)
        if info["runtimeSHA256"] != hashes[runtime]:
            raise ValueError("Packaged runtime does not match SDK metadata")
        for library in info.get("nativeLibraries", []):
            if hashes.get(library["path"]) != library["sha256"]:
                raise ValueError("Packaged native library does not match SDK metadata")
        return manifest


def export_game(tool, runtime_install, project, recipe, output):
    tool, runtime_install, project, recipe = (Path(path).resolve(strict=True) for path in (tool, runtime_install, project, recipe))
    output = Path(output).absolute()
    parent = output.parent.resolve(strict=True)
    output = parent / output.name
    if output.exists() or output.is_symlink():
        raise FileExistsError("Export output already exists: " + str(output))
    plan = engine_plan(tool, project, recipe)
    source_root = project.parent
    bin_root = (runtime_install / "bin").resolve(strict=True)
    if not bin_root.is_relative_to(runtime_install):
        raise ValueError("Runtime binary directory escapes its installation")
    binaries = [path for path in bin_root.iterdir() if path.name in ("AsterRuntime", "AsterRuntime.exe") and path.is_file()]
    if len(binaries) != 1:
        raise ValueError("Runtime installation must contain exactly one AsterRuntime executable")
    info_path = runtime_install / "AsterRuntimeInfo.json"
    if not info_path.resolve(strict=True).is_relative_to(runtime_install) or info_path.stat().st_size > 65536:
        raise ValueError("Invalid runtime SDK metadata path or size")
    info_bytes = info_path.read_bytes()
    runtime_info = runtime_metadata(info_bytes, binaries[0].name)
    stage = Path(tempfile.mkdtemp(prefix=".aster-export-", dir=parent))
    records = []
    used = set()
    total = 0

    def register(name, data=None, source=None, allowed_root=None, executable=False):
        nonlocal total
        local = relative_path(name)
        if path_key(name) in used or len(used) >= MAX_FILES - 1:
            raise ValueError("Duplicate package path or file limit")
        used.add(path_key(name))
        destination = stage / local
        destination.parent.mkdir(parents=True, exist_ok=True)
        digest = hashlib.sha256()
        count = 0
        with destination.open("xb") as target:
            if source is None:
                target.write(data)
                digest.update(data)
                count = len(data)
            else:
                source = source.resolve(strict=True)
                if not source.is_relative_to(allowed_root) or not source.is_file():
                    raise ValueError("Source escapes its root or is not a file")
                with source.open("rb") as stream:
                    before = os.fstat(stream.fileno())
                    if before.st_size > 256 * 1024 * 1024:
                        raise ValueError("Export file exceeds 256 MiB")
                    for chunk in iter(lambda: stream.read(65536), b""):
                        count += len(chunk)
                        if count > before.st_size or total + count > MAX_BYTES:
                            raise ValueError("Source changed or package exceeds size limit")
                        target.write(chunk)
                        digest.update(chunk)
                    after = os.fstat(stream.fileno())
                    if (before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns, after.st_ctime_ns) or count != before.st_size:
                        raise RuntimeError("Source changed during export: " + str(source))
            target.flush()
            os.fsync(target.fileno())
        total += count
        if total > MAX_BYTES:
            raise ValueError("Package exceeds size limit")
        destination.chmod(0o755 if executable else 0o644)
        records.append({"path": name, "bytes": count, "sha256": digest.hexdigest(), "executable": executable})

    try:
        for name in plan["files"]:
            register("Content/" + name, source=source_root / relative_path(name), allowed_root=source_root)
        runtime = binaries[0].name
        register(runtime, source=binaries[0], allowed_root=runtime_install, executable=True)
        if records[-1]["sha256"] != runtime_info["runtimeSHA256"]:
            raise ValueError("Runtime binary does not match SDK metadata")
        for library in runtime_info.get("nativeLibraries", []):
            register(library["path"], source=bin_root / relative_path(library["path"]), allowed_root=runtime_install)
            if records[-1]["sha256"] != library["sha256"]:
                raise ValueError("Native library does not match SDK metadata")
        register("AsterRuntimeInfo.json", data=info_bytes)
        notice_root = (runtime_install / "notices").resolve(strict=True)
        if not notice_root.is_dir() or not notice_root.is_relative_to(runtime_install):
            raise ValueError("Runtime installation has no notices")
        for source in sorted(notice_root.rglob("*")):
            if source.is_file():
                register("notices/" + source.relative_to(notice_root).as_posix(), source=source, allowed_root=runtime_install)
        register("AsterGame.json", data=(json.dumps({"format": "aster.game", "version": 1, "name": plan["name"], "startScene": plan["startScene"]}, indent=2) + "\n").encode("utf-8"))
        validation_project = stage / "Content" / (".validate-" + uuid.uuid4().hex + ".asterproject")
        with validation_project.open("x", encoding="utf-8") as stream:
            json.dump({"format": "aster.project", "version": 1, "name": plan["name"], "startScene": plan["startScene"]}, stream)
        staged = engine_plan(tool, validation_project, recipe)
        if staged != plan:
            raise RuntimeError("Staged package plan differs from the source plan")
        if engine_request(tool, ["check-game", stage]).get("ok") is not True:
            raise ValueError("Packaged game metadata validation failed")
        manifest = {"format": "aster.package", "version": 1, "runtime": runtime, "files": sorted(records, key=lambda record: record["path"])}
        manifest_bytes = (json.dumps(manifest, indent=2) + "\n").encode("utf-8")
        archive = stage / "package.zip"
        with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as package:
            for record in manifest["files"]:
                info = zipfile.ZipInfo(record["path"], date_time=(1980, 1, 1, 0, 0, 0))
                info.create_system = 3
                info.external_attr = (stat.S_IFREG | (0o755 if record["executable"] else 0o644)) << 16
                info.compress_type = zipfile.ZIP_DEFLATED
                with (stage / relative_path(record["path"])).open("rb") as source, package.open(info, "w") as target:
                    shutil.copyfileobj(source, target, 65536)
            info = zipfile.ZipInfo("AsterManifest.json", date_time=(1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.external_attr = (stat.S_IFREG | 0o644) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            package.writestr(info, manifest_bytes)
        verify_package(archive)
        with archive.open("r+b") as stream:
            os.fsync(stream.fileno())
        if os.name == "nt":
            os.rename(archive, output)
        else:
            os.link(archive, output)  # Atomic publication without replacing another file.
        return manifest
    finally:
        if stage.resolve().parent != parent or not stage.name.startswith(".aster-export-"):
            raise RuntimeError("Refusing cleanup outside the reserved export directory")
        shutil.rmtree(stage)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    create = sub.add_parser("create")
    for option in ("scene-tool", "runtime-install", "project", "recipe", "output"):
        create.add_argument("--" + option, required=True, type=Path)
    verify = sub.add_parser("verify")
    verify.add_argument("archive", type=Path)
    args = parser.parse_args()
    packet = {"format": "aster.export.result", "version": 1}
    try:
        if args.command == "verify":
            manifest = verify_package(args.archive)
        else:
            manifest = export_game(args.scene_tool, args.runtime_install, args.project, args.recipe, args.output)
        packet.update(ok=True, runtime=manifest["runtime"], fileCount=len(manifest["files"]))
        print(json.dumps(packet))
        return 0
    except Exception as error:
        packet.update(ok=False, error={"code": type(error).__name__, "message": str(error)})
        print(json.dumps(packet), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
