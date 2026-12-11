"""Exercise export publication, staged dependency checks and package integrity."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile
from PackageStartupChecks import check_startup_metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene_tool", type=Path)
    parser.add_argument("fixtures", type=Path)
    parser.add_argument("scratch", type=Path)
    args = parser.parse_args()
    module_path = Path(__file__).resolve().parents[1] / "tools" / "ExportGame.py"
    specification = importlib.util.spec_from_file_location("aster_export", module_path)
    exporter = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(exporter)
    args.scratch.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(dir=args.scratch.resolve()))
    source, sdk = root / "source", root / "sdk"
    (source / "Scenes").mkdir(parents=True)
    (sdk / "bin").mkdir(parents=True)
    (sdk / "notices").mkdir()
    runtime = "AsterRuntime.exe" if os.name == "nt" else "AsterRuntime"
    (sdk / "bin" / runtime).write_bytes(b"opaque runtime fixture; never executed")
    (sdk / "AsterRuntimeInfo.json").write_text(json.dumps({"format": "aster.runtime", "version": 1, "gameFormatVersion": 1, "runtime": runtime, "runtimeSHA256": hashlib.sha256((sdk / "bin" / runtime).read_bytes()).hexdigest()}), encoding="utf-8")
    (sdk / "notices" / "License.txt").write_text("retained notice", encoding="utf-8")
    created = root / "Created project-\u00e9-\u4e2d\u6587-\U0001f680"
    created_name = 'Created game \u4e2d\u6587 \U0001f680 "quoted" \\'
    creation = subprocess.run([str(args.scene_tool.resolve()), "create-project", str(created), created_name],
                              capture_output=True, text=True, encoding="utf-8", timeout=15, check=True)
    creation_result = json.loads(creation.stdout)
    if (not creation_result["ok"] or creation_result["name"] != created_name
            or not Path(creation_result["project"]).samefile(created / "Game.asterproject")):
        raise RuntimeError("Project creation did not return its manifest path")
    created_manifest = (created / "Game.asterproject").read_bytes()
    repeated = subprocess.run([str(args.scene_tool.resolve()), "create-project", str(created), "Overwrite"],
                              capture_output=True, text=True, encoding="utf-8", timeout=15)
    if repeated.returncode != 1 or (created / "Game.asterproject").read_bytes() != created_manifest:
        raise RuntimeError("Project creation changed an existing directory")
    empty_name = root / "EmptyName"
    invalid = subprocess.run([str(args.scene_tool.resolve()), "create-project", str(empty_name), ""],
                             capture_output=True, text=True, encoding="utf-8", timeout=15)
    if invalid.returncode != 1 or empty_name.exists():
        raise RuntimeError("Empty command-line argument was lost or accepted")
    if os.name == "nt":
        invalid_unicode = root / "InvalidUnicode"
        rejected = subprocess.run([str(args.scene_tool.resolve()), "create-project", str(invalid_unicode), "\ud800"],
                                  capture_output=True, text=True, encoding="utf-8", timeout=15)
        if rejected.returncode != 1 or invalid_unicode.exists() or json.loads(rejected.stderr)["ok"]:
            raise RuntimeError("Invalid native UTF-16 argument was not rejected before writing files")
    starter_archive = root / "Starter.zip"
    exporter.export_game(args.scene_tool, sdk, created / "Game.asterproject", created / "Game.asterexport", starter_archive)
    exporter.verify_package(starter_archive)
    with zipfile.ZipFile(starter_archive) as package:
        if json.loads(package.read("AsterGame.json"))["name"] != created_name:
            raise RuntimeError("Export changed the Unicode game name")
        starter_scene = json.loads(package.read("Content/Main.aster.json"))
        if len(starter_scene["entities"]) != 1 or "Camera" not in starter_scene["entities"][0]["components"]:
            raise RuntimeError("Created project did not export its validated starter scene")
    for name in ("External.gltf", "Triangle.bin", "White.png"):
        shutil.copyfile(args.fixtures / name, source / name)
    scene = {"format": "aster.scene", "version": 1, "entities": [{
        "id": "0b4d5bb5-54e8-4e7d-9e00-000000000700", "components": {
            "Tag": {"name": "Exported"}, "Transform": {"position": [0, 0, 0], "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
            "MeshRenderer": {"asset": "External.gltf", "mesh": 0}}}]}
    scene_path = source / "Scenes" / "Main.aster.json"
    scene_path.write_text(json.dumps(scene), encoding="utf-8")
    project = source / "Game.asterproject"
    project.write_text(json.dumps({"format": "aster.project", "version": 1, "name": "Export test", "startScene": "Scenes/Main.aster.json"}), encoding="utf-8")
    recipe = source / "Game.asterexport"
    recipe_data = {"format": "aster.export", "version": 1, "scenes": [], "assets": ["External.gltf", "White.png", "Triangle.bin"]}
    recipe.write_text(json.dumps(recipe_data), encoding="utf-8")
    output = root / "Game.zip"
    manifest = exporter.export_game(args.scene_tool, sdk, project, recipe, output)
    if exporter.verify_package(output) != manifest or scene_path.read_text(encoding="utf-8") != json.dumps(scene):
        raise RuntimeError("Package verification or source preservation failed")
    original = output.read_bytes()
    check_startup_metadata(exporter, output, root)
    try:
        exporter.export_game(args.scene_tool, sdk, project, recipe, output)
    except FileExistsError:
        pass
    else:
        raise RuntimeError("Export overwrote existing output")
    if output.read_bytes() != original:
        raise RuntimeError("Existing output changed")
    corrupt = root / "Corrupt.zip"
    with zipfile.ZipFile(output) as package, zipfile.ZipFile(corrupt, "x") as changed:
        for info in package.infolist():
            data = package.read(info)
            changed.writestr(info, bytes([data[0] ^ 255]) + data[1:] if info.filename == "Content/Triangle.bin" else data)
    try:
        exporter.verify_package(corrupt)
    except ValueError:
        pass
    else:
        raise RuntimeError("Corrupted asset was accepted")
    for invalid_mode in (0o4000, 0o2000, 0o1000, 0o777):
        for selected in (runtime, "AsterManifest.json"):
            privileged = root / f"InvalidMode-{invalid_mode}-{selected}.zip"
            with zipfile.ZipFile(output) as package, zipfile.ZipFile(privileged, "x") as changed:
                for info in package.infolist():
                    data = package.read(info)
                    if info.filename == selected:
                        info.external_attr |= invalid_mode << 16
                    changed.writestr(info, data)
            try:
                exporter.verify_package(privileged)
            except ValueError:
                pass
            else:
                raise RuntimeError("Invalid Unix permissions were accepted")
    duplicate = root / "DuplicateNames.zip"
    with zipfile.ZipFile(duplicate, "x") as changed:
        changed.writestr("\u00e9.txt", b"first")
        changed.writestr("e\u0301.txt", b"second")
    try:
        exporter.verify_package(duplicate)
    except ValueError:
        pass
    else:
        raise RuntimeError("Unicode-normalized duplicate archive names were accepted")
    response = subprocess.run([sys.executable, str(module_path), "verify", str(corrupt)], capture_output=True, text=True, timeout=10)
    if response.returncode != 1 or json.loads(response.stderr).get("ok") is not False:
        raise RuntimeError("Export CLI error did not use the structured result envelope")
    recipe_data["assets"].remove("Triangle.bin")
    recipe.write_text(json.dumps(recipe_data), encoding="utf-8")
    rejected = root / "MissingDependency.zip"
    try:
        exporter.export_game(args.scene_tool, sdk, project, recipe, rejected)
    except RuntimeError:
        pass
    else:
        raise RuntimeError("Missing transitive glTF dependency was accepted")
    if rejected.exists() or list(root.glob(".aster-export-*")):
        raise RuntimeError("Failed export published output or retained staging data")
    recipe_data["assets"].append("Triangle.bin")
    recipe.write_text(json.dumps(recipe_data), encoding="utf-8")
    (sdk / "bin" / runtime).write_bytes(b"mismatched runtime")
    try:
        exporter.export_game(args.scene_tool, sdk, project, recipe, root / "MismatchedSDK.zip")
    except ValueError:
        pass
    else:
        raise RuntimeError("Mismatched runtime SDK was accepted")
    (sdk / "bin" / runtime).write_bytes(b"opaque runtime fixture; never executed")
    info_file = sdk / "AsterRuntimeInfo.json"
    original_info = json.loads(info_file.read_text(encoding="utf-8"))
    for change in ({"gameFormatVersion": 2}, {"toolchain": "MinGW", "staticMinGWRuntime": False},
                   {"toolchain": "MSVC", "staticMSVCRuntime": False}, {"toolchain": "MSVC"}, {"platform": "Darwin"}):
        info_file.write_text(json.dumps(original_info | change), encoding="utf-8")
        try:
            exporter.export_game(args.scene_tool, sdk, project, recipe, root / "UnsupportedSDK.zip")
        except ValueError:
            pass
        else:
            raise RuntimeError("Unsupported runtime SDK was accepted")
    info_file.write_text(json.dumps(original_info), encoding="utf-8")
    for toolchain, field in (("MinGW", "staticMinGWRuntime"), ("MSVC", "staticMSVCRuntime")):
        info_file.write_text(json.dumps(original_info | {"toolchain": toolchain, field: True}), encoding="utf-8")
        static_output = root / f"Static-{toolchain}.zip"
        exporter.export_game(args.scene_tool, sdk, project, recipe, static_output)
        exporter.verify_package(static_output)
    info_file.write_text(json.dumps(original_info), encoding="utf-8")
    library_name = "libMoltenVK.dylib"
    library_bytes = b"opaque native library fixture; never loaded"
    library_path = sdk / "bin" / library_name
    library_path.write_bytes(library_bytes)
    library_record = {"path": library_name, "sha256": hashlib.sha256(library_bytes).hexdigest()}
    native_info = original_info | {"platform": "Darwin", "nativeLibraries": [library_record]}
    info_file.write_text(json.dumps(native_info), encoding="utf-8")
    native_output = root / "Native.zip"
    exporter.export_game(args.scene_tool, sdk, project, recipe, native_output)
    exporter.verify_package(native_output)
    library_path.write_bytes(b"changed native library")
    try:
        exporter.export_game(args.scene_tool, sdk, project, recipe, root / "MismatchedNative.zip")
    except ValueError:
        pass
    else:
        raise RuntimeError("Mismatched SDK native library was accepted")
    for libraries in (None, [{}], [library_record] * 33,
                      [library_record, library_record | {"path": library_name.upper()}],
                      [library_record | {"path": "../Escape.dylib"}],
                      [library_record | {"path": "Content"}], [library_record | {"path": runtime}]):
        try:
            exporter.runtime_metadata(json.dumps(original_info | {"nativeLibraries": libraries}).encode(), runtime)
        except ValueError:
            pass
        else:
            raise RuntimeError("Invalid SDK native library record was accepted")
    changed_library = b"X" + library_bytes[1:]
    corrupt_native = root / "CorruptNative.zip"
    with zipfile.ZipFile(native_output) as package, zipfile.ZipFile(corrupt_native, "x") as changed:
        for info in package.infolist():
            data = package.read(info)
            if info.filename == library_name:
                data = changed_library
            if info.filename == "AsterManifest.json":
                packet = json.loads(data)
                for record in packet["files"]:
                    if record["path"] == library_name:
                        record["sha256"] = hashlib.sha256(changed_library).hexdigest()
                data = json.dumps(packet).encode()
            changed.writestr(info, data)
    try:
        exporter.verify_package(corrupt_native)
    except ValueError:
        pass
    else:
        raise RuntimeError("Packaged native library was not bound to SDK metadata")
    info_file.write_text(json.dumps(original_info), encoding="utf-8")
    for name in ("../escape", "/absolute", ".", "a//b", "NUL.txt", "A\\B", "C:file"):
        try:
            exporter.relative_path(name)
        except ValueError:
            continue
        raise RuntimeError("Unsafe archive path accepted: " + name)
    print("Export hashes, no-overwrite publication, nested scenes, source preservation and staged glTF dependency checks passed")


if __name__ == "__main__":
    main()
