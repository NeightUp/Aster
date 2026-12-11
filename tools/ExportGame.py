"""Export an explicit validated Aster project into a new standalone game ZIP."""
import argparse
import hashlib
import json
import os
import plistlib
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
BUNDLE_CONTENTS = "AsterGame.app/Contents/"
SIGNATURE_RESOURCE = BUNDLE_CONTENTS + "_CodeSignature/CodeResources"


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
    if "appBundleVersion" in info and (type(info["appBundleVersion"]) is not int or info["appBundleVersion"] != 1 or info.get("platform") != "Darwin"):
        raise ValueError("Unsupported runtime application layout")
    if "minimumMacOSVersion" in info:
        minimum = info["minimumMacOSVersion"]
        if info.get("appBundleVersion") != 1 or not isinstance(minimum, str) or not re.fullmatch(r"[1-9][0-9]{0,2}(?:\.(?:0|[1-9][0-9]?)){0,2}", minimum) or int(minimum.split(".")[0]) < 12:
            raise ValueError("Invalid minimum macOS version")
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


def application_plist(info, name, runtime, bundle_id=None, bundle_version=None):
    """Canonical unsigned bundle metadata; intentionally excludes signing fields."""
    if bundle_id is None:
        bundle_id = "org.example.aster.game-" + hashlib.sha256(name.encode("utf-8")).hexdigest()[:24]
    if bundle_version is None:
        bundle_version = "1.0.0"
    if not isinstance(bundle_id, str) or len(bundle_id) > 255 or not re.fullmatch(r"[A-Za-z][A-Za-z0-9-]*(?:\.[A-Za-z0-9][A-Za-z0-9-]*)+", bundle_id):
        raise ValueError("Bundle identifier must use reverse-DNS ASCII letters, digits and hyphens")
    if not isinstance(bundle_version, str) or not re.fullmatch(r"[1-9][0-9]{0,3}\.(?:0|[1-9][0-9]?)\.(?:0|[1-9][0-9]?)", bundle_version):
        raise ValueError("Bundle version must have three numeric components: 1-9999.0-99.0-99")
    result = {"CFBundleExecutable": runtime, "CFBundlePackageType": "APPL",
              "CFBundleInfoDictionaryVersion": "6.0", "CFBundleName": name,
              "CFBundleDisplayName": name, "CFBundleIdentifier": bundle_id,
              "CFBundleVersion": bundle_version, "CFBundleShortVersionString": bundle_version,
              "NSHighResolutionCapable": True}
    if "minimumMacOSVersion" in info:
        result["LSMinimumSystemVersion"] = info["minimumMacOSVersion"]
    return plistlib.dumps(result, fmt=plistlib.FMT_XML, sort_keys=True)


def game_metadata(data):
    """Check the startup envelope without executing or decoding scene content."""
    if len(data) > 65536:
        raise ValueError("Game metadata exceeds limit")
    game = read_json(data.decode("utf-8-sig"))
    if (not isinstance(game, dict) or set(game) != {"format", "version", "name", "startScene"}
            or game["format"] != "aster.game" or type(game["version"]) is not int or game["version"] != 1
            or not isinstance(game["name"], str) or not 1 <= len(game["name"].encode("utf-8")) <= 256
            or any(ord(c) < 32 or ord(c) == 127 for c in game["name"])):
        raise ValueError("Invalid game startup metadata")
    relative_path(game["startScene"])
    return game


def signing_metadata(value, sources):
    if (not isinstance(value, dict) or set(value) != {"format", "version", "kind", "teamIdentifier", "hardenedRuntime", "sourceBinaries"}
            or value["format"] != "aster.macos.signature" or type(value["version"]) is not int or value["version"] != 1
            or value["kind"] not in ("adhoc", "developer-id") or value["sourceBinaries"] != sources):
        raise ValueError("Invalid signed application provenance")
    if value["kind"] == "adhoc":
        if value["teamIdentifier"] is not None or value["hardenedRuntime"] is not False:
            raise ValueError("Invalid ad-hoc signature metadata")
    elif (not isinstance(value["teamIdentifier"], str) or not re.fullmatch(r"[A-Z0-9]{10}", value["teamIdentifier"])
          or value["hardenedRuntime"] is not True):
        raise ValueError("Developer ID signing requires a Team ID and hardened runtime")
    return value


def codesign(arguments):
    result = subprocess.run(["/usr/bin/codesign", *map(str, arguments)], capture_output=True, timeout=60)
    output = result.stdout + result.stderr
    if result.returncode or len(output) > 4 * 1024 * 1024:
        raise RuntimeError("macOS code signing failed: " + output[:65536].decode("utf-8", errors="replace"))
    return output.decode("utf-8", errors="replace")


def mac_signature(application):
    display = codesign(["--display", "--verbose=4", application])
    formats = re.findall(r"^Format=(.*)$", display, re.MULTILINE)
    if len(formats) != 1 or not re.search(r"\bMach-O thin \([A-Za-z0-9_]+\)$", formats[0]):
        raise ValueError("Signed archive verification currently requires a single-architecture Mach-O application")
    teams = re.findall(r"^TeamIdentifier=(.*)$", display, re.MULTILINE)
    flags = re.findall(r"^CodeDirectory\b[^\r\n]*\bflags=0x([0-9a-fA-F]+)", display, re.MULTILINE)
    if len(teams) != 1 or len(flags) != 1:
        raise ValueError("Cannot inspect application signature identity/flags")
    adhoc = re.search(r"^Signature=adhoc$", display, re.MULTILINE) is not None
    if adhoc and teams[0].strip() not in ("not set", "notset"):
        raise ValueError("Ad-hoc signature unexpectedly has a Team ID")
    if not adhoc and not re.search(r"^Timestamp=.+$", display, re.MULTILINE):
        raise ValueError("Developer ID application has no secure timestamp")
    return {"kind": "adhoc" if adhoc else "developer-id", "teamIdentifier": None if adhoc else teams[0].strip(),
            "hardenedRuntime": bool(int(flags[0], 16) & 0x10000)}


def verify_mac_application(application, signature, libraries):
    if sys.platform != "darwin":
        raise ValueError("Native application signature verification requires macOS")
    if mac_signature(application) != {key: signature[key] for key in ("kind", "teamIdentifier", "hardenedRuntime")}:
        raise ValueError("Native application signature does not match manifest metadata")
    options = ["--verify", "--deep", "--strict"]
    if signature["kind"] == "developer-id":
        # Require Apple's Developer ID chain, not a matching certificate label.
        team = signature["teamIdentifier"]
        if not isinstance(team, str) or not re.fullmatch(r"[A-Z0-9]{10}", team):
            raise ValueError("Invalid publisher Team ID")
        requirement = ('=anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.6] exists '
                       'and certificate leaf[field.1.2.840.113635.100.6.1.13] exists '
                       f'and certificate leaf[subject.OU] = "{team}"')
        options += ["--test-requirement", requirement]
    for item in [application, *libraries]:
        codesign([*options, item])


def sign_mac_application(application, identity, libraries):
    if sys.platform != "darwin":
        raise ValueError("Application signing requires macOS")
    options = ["--force", "--sign", identity, "--timestamp=none" if identity == "-" else "--timestamp"]
    for library in libraries:
        codesign([*options, library])
    codesign([*options, "--options=0" if identity == "-" else "--options=runtime", application])
    signature = mac_signature(application)
    if signature["kind"] != ("adhoc" if identity == "-" else "developer-id"):
        raise ValueError("Signing identity produced an unexpected signature kind")
    if signature["hardenedRuntime"] != (identity != "-"):
        raise ValueError("Signing identity produced unexpected hardened-runtime flags")
    verify_mac_application(application, signature, libraries)
    return signature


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
        for entry in entries:
            for parent in PurePosixPath(entry.filename).parents:
                if str(parent) != "." and path_key(str(parent)) in names:
                    raise ValueError("Package file conflicts with an ancestor directory")
        manifest_entry = package.getinfo("AsterManifest.json")
        if manifest_entry.file_size > 4 * 1024 * 1024:
            raise ValueError("Package manifest exceeds limit")
        if ((manifest_entry.external_attr >> 16) & 0o7777) != 0o644:
            raise ValueError("Invalid package manifest permissions")
        manifest = read_json(package.read(manifest_entry))
        version = manifest.get("version") if isinstance(manifest, dict) else None
        fields = {"format", "version", "runtime", "files"} | ({"signing"} if version == 3 else set())
        if not isinstance(manifest, dict) or set(manifest) != fields or manifest["format"] != "aster.package" or type(version) is not int or version not in (1, 2, 3) or not isinstance(manifest["files"], list):
            raise ValueError("Invalid package manifest")
        runtime = manifest["runtime"]
        runtime_path = relative_path(runtime)
        application = version in (2, 3)
        resources = BUNDLE_CONTENTS + "Resources/" if application else ""
        frameworks = BUNDLE_CONTENTS + "Frameworks/" if application else ""
        if (application and runtime != BUNDLE_CONTENTS + "MacOS/" + runtime_path.name) or (not application and len(runtime_path.parts) != 1):
            raise ValueError("Runtime path does not match package layout")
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
        if expected != {entry.filename for entry in entries} or runtime not in expected or resources + "AsterGame.json" not in expected or resources + "AsterRuntimeInfo.json" not in expected:
            raise ValueError("Package contents do not match manifest")
        game_entry = package.getinfo(resources + "AsterGame.json")
        if game_entry.file_size > 65536:
            raise ValueError("Game metadata exceeds limit")
        game = game_metadata(package.read(game_entry))
        if resources + "Content/" + game["startScene"] not in hashes:
            raise ValueError("Game start scene is missing from package content")
        if package.getinfo(resources + "AsterRuntimeInfo.json").file_size > 65536:
            raise ValueError("Runtime SDK metadata exceeds limit")
        info = runtime_metadata(package.read(resources + "AsterRuntimeInfo.json"), runtime_path.name)
        sources = {runtime: info["runtimeSHA256"]}
        sources.update({frameworks + library["path"]: library["sha256"] for library in info.get("nativeLibraries", [])})
        if version == 3:
            signing_metadata(manifest["signing"], sources)
            if SIGNATURE_RESOURCE not in hashes:
                raise ValueError("Signed application has no resource seal")
        elif info["runtimeSHA256"] != hashes[runtime]:
            raise ValueError("Packaged runtime does not match SDK metadata")
        for library in info.get("nativeLibraries", []):
            if frameworks + library["path"] not in hashes or (version != 3 and hashes[frameworks + library["path"]] != library["sha256"]):
                raise ValueError("Packaged native library does not match SDK metadata")
        if application:
            if info.get("appBundleVersion") != 1:
                raise ValueError("Runtime SDK does not support application bundles")
            plist_path = BUNDLE_CONTENTS + "Info.plist"
            if package.getinfo(plist_path).file_size > 65536:
                raise ValueError("Application plist exceeds limit")
            data = package.read(plist_path)
            plist = plistlib.loads(data)
            if not isinstance(plist, dict) or not isinstance(plist.get("CFBundleIdentifier"), str) or not isinstance(plist.get("CFBundleVersion"), str):
                raise ValueError("Invalid application plist")
            if data != application_plist(info, game["name"], runtime_path.name, plist["CFBundleIdentifier"], plist["CFBundleVersion"]):
                raise ValueError("Application plist does not match canonical package metadata")
            allowed = {runtime, plist_path, resources + "AsterGame.json", resources + "AsterRuntimeInfo.json"}
            allowed.update(frameworks + library["path"] for library in info.get("nativeLibraries", []))
            if version == 3:
                allowed.add(SIGNATURE_RESOURCE)
            for name in hashes:
                if name not in allowed and not name.startswith((resources + "Content/", resources + "notices/")):
                    raise ValueError("Unexpected file outside application layout")
        return manifest


def verify_native_package(archive, expected_team=None):
    if sys.platform != "darwin":
        raise ValueError("Native application signature verification requires macOS")
    if expected_team is not None and (not isinstance(expected_team, str) or not re.fullmatch(r"[A-Z0-9]{10}", expected_team)):
        raise ValueError("Expected publisher Team ID must contain ten uppercase letters/digits")
    # Copy before validating/extracting so replacement of the caller's archive
    # cannot introduce unchecked ZIP entries between those operations.
    with tempfile.TemporaryDirectory(prefix="aster-native-signature-") as temporary:
        root = Path(temporary)
        copied = root / "Game.zip"
        descriptor = os.open(archive, os.O_RDONLY | getattr(os, "O_NONBLOCK", 0))
        try:
            source = os.fdopen(descriptor, "rb")
        except BaseException:
            os.close(descriptor)
            raise
        with source, copied.open("xb") as target:
            before = os.fstat(source.fileno())
            if not stat.S_ISREG(before.st_mode):
                raise ValueError("Signature verification requires a regular archive file")
            count = 0
            for chunk in iter(lambda: source.read(65536), b""):
                count += len(chunk)
                if count > 2 * MAX_BYTES:
                    raise ValueError("Native signature archive exceeds 2 GiB")
                target.write(chunk)
            after = os.fstat(source.fileno())
            if (before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (after.st_size, after.st_mtime_ns, after.st_ctime_ns) or count != before.st_size:
                raise RuntimeError("Archive changed while copying for signature verification")
        manifest = verify_package(copied)
        if manifest["version"] != 3:
            raise ValueError("Native signature verification requires a signed version-3 archive")
        signature = manifest["signing"]
        if expected_team is not None and signature["teamIdentifier"] != expected_team:
            raise ValueError("Signed package does not match the expected publisher Team ID")
        extracted = root / "extracted"
        with zipfile.ZipFile(copied) as package:
            package.extractall(extracted)
        for record in manifest["files"]:
            (extracted / relative_path(record["path"])).chmod(0o755 if record["executable"] else 0o644)
        executable = extracted / relative_path(manifest["runtime"])
        libraries = [extracted / relative_path(name) for name in signature["sourceBinaries"] if name != manifest["runtime"]]
        verify_mac_application(executable.parents[2], signature, libraries)
        return manifest


def export_game(tool, runtime_install, project, recipe, output, bundle_id=None, bundle_version=None, macos_sign_identity=None):
    if macos_sign_identity is not None:
        if (not isinstance(macos_sign_identity, str) or not macos_sign_identity.strip()
                or len(macos_sign_identity.encode("utf-8")) > 1024 or any(ord(c) < 32 or ord(c) == 127 for c in macos_sign_identity)):
            raise ValueError("Invalid macOS signing identity")
        if sys.platform != "darwin":
            raise ValueError("Application signing requires macOS")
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
    application = runtime_info.get("appBundleVersion") == 1
    if macos_sign_identity is not None and not application:
        raise ValueError("Application signing requires an application-capable macOS SDK")
    if not application and (bundle_id is not None or bundle_version is not None):
        raise ValueError("Bundle options require an application-capable macOS SDK")
    resources = BUNDLE_CONTENTS + "Resources/" if application else ""
    frameworks = BUNDLE_CONTENTS + "Frameworks/" if application else ""
    runtime = (BUNDLE_CONTENTS + "MacOS/" if application else "") + binaries[0].name
    plist = application_plist(runtime_info, plan["name"], binaries[0].name, bundle_id, bundle_version) if application else None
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
            register(resources + "Content/" + name, source=source_root / relative_path(name), allowed_root=source_root)
        register(runtime, source=binaries[0], allowed_root=runtime_install, executable=True)
        if records[-1]["sha256"] != runtime_info["runtimeSHA256"]:
            raise ValueError("Runtime binary does not match SDK metadata")
        for library in runtime_info.get("nativeLibraries", []):
            register(frameworks + library["path"], source=bin_root / relative_path(library["path"]), allowed_root=runtime_install)
            if records[-1]["sha256"] != library["sha256"]:
                raise ValueError("Native library does not match SDK metadata")
        register(resources + "AsterRuntimeInfo.json", data=info_bytes)
        notice_root = (runtime_install / "notices").resolve(strict=True)
        if not notice_root.is_dir() or not notice_root.is_relative_to(runtime_install):
            raise ValueError("Runtime installation has no notices")
        for source in sorted(notice_root.rglob("*")):
            if source.is_file():
                register(resources + "notices/" + source.relative_to(notice_root).as_posix(), source=source, allowed_root=runtime_install)
        register(resources + "AsterGame.json", data=(json.dumps({"format": "aster.game", "version": 1, "name": plan["name"], "startScene": plan["startScene"]}, indent=2) + "\n").encode("utf-8"))
        if application:
            register(BUNDLE_CONTENTS + "Info.plist", data=plist)
        payload = stage / relative_path(resources.rstrip("/")) if resources else stage
        validation_project = payload / "Content" / (".validate-" + uuid.uuid4().hex + ".asterproject")
        with validation_project.open("x", encoding="utf-8") as stream:
            json.dump({"format": "aster.project", "version": 1, "name": plan["name"], "startScene": plan["startScene"]}, stream)
        staged = engine_plan(tool, validation_project, recipe)
        if staged != plan:
            raise RuntimeError("Staged package plan differs from the source plan")
        if engine_request(tool, ["check-game", payload]).get("ok") is not True:
            raise ValueError("Packaged game metadata validation failed")
        validation_project.unlink()  # A validation-only file must never enter a signed resource seal.
        manifest = {"format": "aster.package", "version": 2 if application else 1, "runtime": runtime, "files": sorted(records, key=lambda record: record["path"])}
        if macos_sign_identity is not None:
            app = stage / "AsterGame.app"
            libraries = [stage / relative_path(frameworks + library["path"]) for library in runtime_info.get("nativeLibraries", [])]
            signature = sign_mac_application(app, macos_sign_identity, libraries)
            sources = {runtime: runtime_info["runtimeSHA256"]}
            sources.update({frameworks + library["path"]: library["sha256"] for library in runtime_info.get("nativeLibraries", [])})
            signature.update(format="aster.macos.signature", version=1, sourceBinaries=sources)
            signing_metadata(signature, sources)
            known = {record["path"] for record in records}
            actual = set()
            for path in stage.rglob("*"):
                if path.is_symlink() or (not path.is_file() and not path.is_dir()):
                    raise ValueError("Signing created an unsupported filesystem entry")
                if path.is_file():
                    actual.add(path.relative_to(stage).as_posix())
            if actual != known | {SIGNATURE_RESOURCE}:
                raise ValueError("Signing changed the application file inventory unexpectedly")
            records.append({"path": SIGNATURE_RESOURCE, "executable": False})
            total = 0
            for record in records:
                path = stage / relative_path(record["path"])
                path.chmod(0o755 if record["executable"] else 0o644)
                count, digest = 0, hashlib.sha256()
                with path.open("rb") as stream:
                    before = os.fstat(stream.fileno())
                    for chunk in iter(lambda: stream.read(65536), b""):
                        count += len(chunk)
                        if count > 256 * 1024 * 1024 or total + count > MAX_BYTES:
                            raise ValueError("Signed package exceeds payload limits")
                        digest.update(chunk)
                    after = os.fstat(stream.fileno())
                if (before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (after.st_size, after.st_mtime_ns, after.st_ctime_ns) or count != before.st_size:
                    raise RuntimeError("Signed file changed while hashing")
                total += count
                record.update(bytes=count, sha256=digest.hexdigest())
            verify_mac_application(app, signature, libraries)
            manifest.update(version=3, signing=signature, files=sorted(records, key=lambda record: record["path"]))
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
    create.add_argument("--bundle-id")
    create.add_argument("--bundle-version")
    create.add_argument("--macos-sign-identity", help="macOS Developer ID identity, or '-' for ad-hoc QA signing")
    verify = sub.add_parser("verify")
    verify.add_argument("archive", type=Path)
    verify.add_argument("--native-signature", action="store_true", help="Verify the macOS code signature after portable integrity checks")
    verify.add_argument("--team-id", help="Require this Developer ID publisher Team ID (with --native-signature)")
    args = parser.parse_args()
    if args.command == "verify" and args.team_id is not None and not args.native_signature:
        parser.error("--team-id requires --native-signature")
    packet = {"format": "aster.export.result", "version": 1}
    try:
        if args.command == "verify":
            manifest = verify_native_package(args.archive, args.team_id) if args.native_signature else verify_package(args.archive)
        else:
            manifest = export_game(args.scene_tool, args.runtime_install, args.project, args.recipe, args.output, args.bundle_id, args.bundle_version, args.macos_sign_identity)
        packet.update(ok=True, runtime=manifest["runtime"], fileCount=len(manifest["files"]))
        print(json.dumps(packet))
        return 0
    except Exception as error:
        packet.update(ok=False, error={"code": type(error).__name__, "message": str(error)})
        print(json.dumps(packet), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
