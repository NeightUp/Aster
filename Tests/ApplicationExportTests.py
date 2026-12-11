"""Portable application archive checks; opaque macOS fixtures are never executed."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import plistlib
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile
from unittest.mock import patch
from PackageStartupChecks import check_startup_metadata


def reject(function):
    try:
        function()
    except (ValueError, KeyError, plistlib.InvalidFileException):
        return
    raise RuntimeError("Expected application export rejection")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene_tool", type=Path)
    parser.add_argument("scratch", type=Path)
    args = parser.parse_args()
    module_path = Path(__file__).resolve().parents[1] / "tools" / "ExportGame.py"
    spec = importlib.util.spec_from_file_location("aster_export", module_path)
    exporter = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(exporter)
    args.scratch.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(dir=args.scratch.resolve()))
    project = root / "Project"
    name = 'Application \u4e2d\u6587 \U0001f680 <&> "quoted"'
    subprocess.run([str(args.scene_tool.resolve()), "create-project", str(project), name],
                   capture_output=True, check=True, timeout=15)
    fixtures = Path(__file__).resolve().parent / "Fixtures"
    for asset in ("External.gltf", "Triangle.bin", "White.png"):
        shutil.copyfile(fixtures / asset, project / asset)
    scene_file = project / "Main.aster.json"
    scene = json.loads(scene_file.read_text(encoding="utf-8"))
    scene["entities"][0]["components"]["MeshRenderer"] = {"asset": "External.gltf", "mesh": 0}
    scene_file.write_text(json.dumps(scene), encoding="utf-8")
    recipe_file = project / "Game.asterexport"
    recipe = json.loads(recipe_file.read_text(encoding="utf-8"))
    recipe["assets"] = ["External.gltf", "Triangle.bin", "White.png"]
    recipe_file.write_text(json.dumps(recipe), encoding="utf-8")
    sdk = root / "sdk"
    (sdk / "bin").mkdir(parents=True)
    (sdk / "notices").mkdir()
    (sdk / "notices" / "License.txt").write_text("retained license", encoding="utf-8")
    binary = b"opaque macOS executable; never executed"
    library = b"opaque MoltenVK; never loaded"
    (sdk / "bin" / "AsterRuntime").write_bytes(binary)
    (sdk / "bin" / "libMoltenVK.dylib").write_bytes(library)
    info = {"format": "aster.runtime", "version": 1, "gameFormatVersion": 1,
            "runtime": "AsterRuntime", "runtimeSHA256": hashlib.sha256(binary).hexdigest(),
            "platform": "Darwin", "appBundleVersion": 1, "minimumMacOSVersion": "12.0",
            "nativeLibraries": [{"path": "libMoltenVK.dylib", "sha256": hashlib.sha256(library).hexdigest()}]}
    info_path = sdk / "AsterRuntimeInfo.json"
    info_path.write_text(json.dumps(info), encoding="utf-8")
    def export(output, **options):
        return exporter.export_game(args.scene_tool, sdk, project / "Game.asterproject",
                                    project / "Game.asterexport", root / output, **options)
    output = root / "Application.zip"
    manifest = export(output.name)
    if manifest["version"] != 2 or manifest["runtime"] != exporter.BUNDLE_CONTENTS + "MacOS/AsterRuntime" or exporter.verify_package(output) != manifest:
        raise RuntimeError("Application layout or round trip failed")
    resources = exporter.BUNDLE_CONTENTS + "Resources/"
    check_startup_metadata(exporter, output, root)
    plist_path = exporter.BUNDLE_CONTENTS + "Info.plist"
    library_path = exporter.BUNDLE_CONTENTS + "Frameworks/libMoltenVK.dylib"
    with zipfile.ZipFile(output) as package:
        raw_plist = package.read(plist_path)
        plist = plistlib.loads(raw_plist)
        if (plist["CFBundleName"] != name or plist["CFBundleDisplayName"] != name
                or plist["LSMinimumSystemVersion"] != "12.0"
                or plist["CFBundleExecutable"] != "AsterRuntime"
                or plist["CFBundleVersion"] != "1.0.0"
                or not plist["CFBundleIdentifier"].startswith("org.example.aster.game-")
                or package.read(library_path) != library
                or package.read(resources + "notices/License.txt") != b"retained license"
                or json.loads(package.read(resources + "AsterGame.json"))["name"] != name):
            raise RuntimeError("Application metadata/resources changed")
        for entry in package.infolist():
            if stat.S_IMODE(entry.external_attr >> 16) != (0o755 if entry.filename == manifest["runtime"] else 0o644):
                raise RuntimeError("Application executable permissions changed")
    repeat = root / "Repeat.zip"
    export(repeat.name)
    if repeat.read_bytes() != output.read_bytes():
        raise RuntimeError("Application output is not deterministic")
    custom = root / "Custom.zip"
    command = [sys.executable, str(module_path), "create", "--scene-tool", str(args.scene_tool.resolve()),
               "--runtime-install", str(sdk), "--project", str(project / "Game.asterproject"),
               "--recipe", str(project / "Game.asterexport"), "--output", str(custom),
               "--bundle-id", "com.example.AsterGame", "--bundle-version", "42.7.9"]
    result = subprocess.run(command, capture_output=True, timeout=30, check=True)
    if json.loads(result.stdout)["runtime"] != manifest["runtime"]:
        raise RuntimeError("CLI did not return the application executable path")
    with zipfile.ZipFile(custom) as package:
        custom_plist = plistlib.loads(package.read(plist_path))
        if custom_plist["CFBundleIdentifier"] != "com.example.AsterGame" or custom_plist["CFBundleVersion"] != "42.7.9":
            raise RuntimeError("Explicit application options were lost")
    for key, values in {"bundle_id": ["", "com", "com..game", "com.example/game", "com.\u4e2d\u6587", "a." + "b" * 255],
                        "bundle_version": ["", "0.1.0", "1", "1.2", "1.2.3.4", "1.100.0", "10000.0.0", "1.01.0", "1.0.0beta"]}.items():
        for value in values:
            reject(lambda: export("Invalid.zip", **{key: value}))
            if (root / "Invalid.zip").exists():
                raise RuntimeError("Invalid bundle options published output")
    for change in ({"appBundleVersion": True}, {"appBundleVersion": 2}, {"platform": "Linux"},
                   {"minimumMacOSVersion": 12}, {"minimumMacOSVersion": "11.9"},
                   {"minimumMacOSVersion": "12.0/escape"}, {"minimumMacOSVersion": "12.00"}):
        reject(lambda: exporter.runtime_metadata(json.dumps(info | change).encode(), "AsterRuntime"))
    # Recompute the outer manifest to ensure semantic checks cannot be bypassed
    # merely by updating ZIP file hashes. Hashes are integrity, not authentication.
    def rewrite(label, changes=None, renames=None, version=None):
        changes, renames = changes or {}, renames or {}
        target = root / (label + ".zip")
        with zipfile.ZipFile(output) as package, zipfile.ZipFile(target, "x") as changed:
            packet = json.loads(package.read("AsterManifest.json"))
            if version is not None:
                packet["version"] = version
            for record in packet["files"]:
                old = record["path"]
                data = changes.get(old, package.read(old))
                record["path"] = renames.get(old, old)
                record["bytes"] = len(data)
                record["sha256"] = hashlib.sha256(data).hexdigest()
                entry = package.getinfo(old)
                entry.filename = record["path"]
                changed.writestr(entry, data)
            changed.writestr(package.getinfo("AsterManifest.json"), json.dumps(packet).encode())
        reject(lambda: exporter.verify_package(target))
    for key, value in (("CFBundleExecutable", "Other"), ("CFBundlePackageType", "BNDL"),
                       ("CFBundleDisplayName", "Changed"), ("LSMinimumSystemVersion", "11.0"),
                       ("NSHighResolutionCapable", 1), ("CFBundleIdentifier", "bad/id"),
                       ("CFBundleVersion", "0.0.0"), ("Unexpected", "field")):
        rewrite("Plist-" + key, {plist_path: plistlib.dumps(plist | {key: value})})
    rewrite("DuplicatePlist", {plist_path: raw_plist.replace(b"</dict>", b"<key>CFBundleVersion</key><string>1.0.0</string></dict>")})
    rewrite("BinaryPlist", {plist_path: plistlib.dumps(plist, fmt=plistlib.FMT_BINARY)})
    rewrite("OversizedPlist", {plist_path: b" " * 65537})
    rewrite("LibraryHash", {library_path: b"changed native library"})
    rewrite("RuntimeHash", {manifest["runtime"]: b"changed runtime"})
    rewrite("MissingCapability", {resources + "AsterRuntimeInfo.json": json.dumps(info | {"appBundleVersion": 2}).encode()})
    rewrite("MovedLibrary", renames={library_path: exporter.BUNDLE_CONTENTS + "Resources/libMoltenVK.dylib"})
    rewrite("OutsideResource", renames={resources + "notices/License.txt": "Outside.txt"})
    rewrite("DowngradedLayout", version=1)
    # Opaque signatures exercise archive/provenance contracts on every host.
    # Native codesign and actual signed startup are separate macOS checks.
    original_archive = output.read_bytes()
    def fake_sign(application, identity, libraries):
        if identity != "-" or list(application.rglob(".validate-*")):
            raise RuntimeError("Signing received an invalid identity or a validation-only resource")
        runtime_file = application / "Contents" / "MacOS" / "AsterRuntime"
        runtime_file.write_bytes(binary + b" opaque signature")
        for native in libraries:
            native.write_bytes(library + b" opaque signature")
        seal = application / "Contents" / "_CodeSignature" / "CodeResources"
        seal.parent.mkdir()
        seal.write_bytes(b"opaque seal, never cryptographically verified")
        return {"kind": "adhoc", "teamIdentifier": None, "hardenedRuntime": False}
    signed_output = root / "Signed.zip"
    with patch.object(sys, "platform", "darwin"), patch.object(exporter, "sign_mac_application", fake_sign), patch.object(exporter, "verify_mac_application"):
        signed = export(signed_output.name, macos_sign_identity="-")
    if signed["version"] != 3 or exporter.verify_package(signed_output) != signed:
        raise RuntimeError("Signed application archive round trip failed")
    with zipfile.ZipFile(signed_output) as package:
        if (package.read(signed["runtime"]) != binary + b" opaque signature"
                or package.read(library_path) != library + b" opaque signature"
                or json.loads(package.read(resources + "AsterRuntimeInfo.json")) != info
                or exporter.SIGNATURE_RESOURCE not in package.namelist()
                or any(".validate-" in name for name in package.namelist())):
            raise RuntimeError("Signed payload, original SDK provenance or resource inventory changed")
    if (sdk / "bin" / "AsterRuntime").read_bytes() != binary or (sdk / "bin" / "libMoltenVK.dylib").read_bytes() != library or output.read_bytes() != original_archive:
        raise RuntimeError("Signing modified its source SDK or unsigned archive")
    for index, change in enumerate((
            lambda packet: packet["signing"].update(sourceBinaries={}),
            lambda packet: packet["signing"].update(teamIdentifier="ABCDEFGHIJ"),
            lambda packet: packet["signing"].update(hardenedRuntime=True),
            lambda packet: packet["signing"].update(version=True),
            lambda packet: packet["signing"].update(kind="other"),
            lambda packet: packet["signing"].update(extra=True),
            lambda packet: packet.update(version=2))):
        changed_path = root / f"Signed-invalid-{index}.zip"
        with zipfile.ZipFile(signed_output) as package, zipfile.ZipFile(changed_path, "x") as changed:
            packet = json.loads(package.read("AsterManifest.json"))
            change(packet)
            for entry in package.infolist():
                changed.writestr(entry, json.dumps(packet).encode() if entry.filename == "AsterManifest.json" else package.read(entry))
        reject(lambda: exporter.verify_package(changed_path))
    inspected = []
    signed_bytes = signed_output.read_bytes()
    def fake_verify(application, signature, libraries):
        inspected.append(application)
        if not application.is_dir() or signature["kind"] != "adhoc" or len(libraries) != 1:
            raise RuntimeError("Native verifier did not receive the checked extracted application")
    with patch.object(sys, "platform", "darwin"), patch.object(exporter, "verify_mac_application", fake_verify):
        if exporter.verify_native_package(signed_output) != signed:
            raise RuntimeError("Native verification changed the archive manifest")
        reject(lambda: exporter.verify_native_package(signed_output, "ABCDEFGHIJ"))
        reject(lambda: exporter.verify_native_package(output))
    if len(inspected) != 1 or inspected[0].exists() or signed_output.read_bytes() != signed_bytes:
        raise RuntimeError("Native verification retained extraction state or changed the checked archive")
    def failed_verify(application, signature, libraries):
        inspected.append(application)
        raise RuntimeError("Intentional native signature verification failure")
    with patch.object(sys, "platform", "darwin"), patch.object(exporter, "verify_mac_application", failed_verify):
        try:
            exporter.verify_native_package(signed_output)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("Expected native signature verification failure")
    if inspected[-1].exists() or signed_output.read_bytes() != signed_bytes:
        raise RuntimeError("Failed native verification retained its copy or modified the archive")
    def failed_sign(application, identity, libraries):
        fake_sign(application, identity, libraries)
        raise RuntimeError("Intentional signing failure after staged binary changes")
    with patch.object(sys, "platform", "darwin"), patch.object(exporter, "sign_mac_application", failed_sign):
        try:
            export("FailedSigning.zip", macos_sign_identity="-")
        except RuntimeError:
            pass
        else:
            raise RuntimeError("Expected signing failure")
    if (root / "FailedSigning.zip").exists() or list(root.glob(".aster-export-*")) or (sdk / "bin" / "AsterRuntime").read_bytes() != binary:
        raise RuntimeError("Failed signing published output, retained staging or changed the SDK")
    for identity in ("", " ", "bad\nidentity", "bad\x00identity", 7, "a" * 1025):
        reject(lambda: export("InvalidIdentity.zip", macos_sign_identity=identity))
    thin = "Executable=/tmp/flags=0x7/Game.app/Contents/MacOS/AsterRuntime\nFormat=app bundle with Mach-O thin (arm64)\n"
    for identity, display in (("-", "TeamIdentifier=not set\nSignature=adhoc\nCodeDirectory flags=0x2(adhoc)\n"),
                              ("Developer ID fixture", "TeamIdentifier=ABCDEFGHIJ\nCodeDirectory flags=0x10000(runtime)\nTimestamp=fixture\n")):
        commands = []
        def simulated_codesign(arguments):
            commands.append(arguments)
            return thin + display if "--display" in arguments else ""
        with patch.object(sys, "platform", "darwin"), patch.object(exporter, "codesign", simulated_codesign):
            signature = exporter.sign_mac_application(Path("Application.app"), identity, [Path("library.dylib")])
        if commands[0][-1] != Path("library.dylib") or commands[1][-1] != Path("Application.app") or "--deep" in commands[0] or "--deep" in commands[1]:
            raise RuntimeError("Native signing order or options changed")
        if identity == "-":
            if signature["kind"] != "adhoc" or "--timestamp=none" not in commands[1] or "--options=0" not in commands[1]:
                raise RuntimeError("Ad-hoc signing unexpectedly requests publisher policy")
        else:
            requirements = [call[call.index("--test-requirement") + 1] for call in commands if "--test-requirement" in call]
            if (signature["teamIdentifier"] != "ABCDEFGHIJ" or "--timestamp" not in commands[1] or "--options=runtime" not in commands[1]
                    or len(requirements) != 2 or any('anchor apple generic' not in requirement or '1.2.840.113635.100.6.1.13' not in requirement
                                                    or '"ABCDEFGHIJ"' not in requirement for requirement in requirements)):
                raise RuntimeError("Developer ID verification omitted publisher chain, Team ID or hardened runtime")
    for display in ("", "TeamIdentifier=BAD\nCodeDirectory flags=0x10000(runtime)\nTimestamp=fixture\n",
                    "TeamIdentifier=ABCDEFGHIJ\nCodeDirectory flags=0x0\nTimestamp=fixture\n",
                    "TeamIdentifier=ABCDEFGHIJ\nCodeDirectory flags=0x10000(runtime)\n",
                    "TeamIdentifier=ABCDEFGHIJ\nTeamIdentifier=KLMNOPQRST\nCodeDirectory flags=0x10000\n"):
        with patch.object(sys, "platform", "darwin"), patch.object(exporter, "codesign", return_value=thin + display):
            reject(lambda: exporter.sign_mac_application(Path("Application.app"), "Developer ID fixture", []))
    universal = "Format=app bundle with Mach-O universal (x86_64 arm64)\nTeamIdentifier=not set\nSignature=adhoc\nCodeDirectory flags=0x2\n"
    with patch.object(sys, "platform", "darwin"), patch.object(exporter, "codesign", return_value=universal):
        reject(lambda: exporter.sign_mac_application(Path("Application.app"), "-", []))
    recipe["assets"].remove("Triangle.bin")
    recipe_file.write_text(json.dumps(recipe), encoding="utf-8")
    try:
        export("MissingDependency.zip")
    except RuntimeError:
        pass
    else:
        raise RuntimeError("Application staging accepted an omitted glTF dependency")
    if (root / "MissingDependency.zip").exists() or list(root.glob(".aster-export-*")):
        raise RuntimeError("Failed application validation published output or retained staging")
    recipe["assets"].append("Triangle.bin")
    recipe_file.write_text(json.dumps(recipe), encoding="utf-8")
    legacy = dict(info)
    del legacy["appBundleVersion"], legacy["minimumMacOSVersion"]
    info_path.write_text(json.dumps(legacy), encoding="utf-8")
    legacy_manifest = export("Legacy.zip")
    if legacy_manifest["version"] != 1 or legacy_manifest["runtime"] != "AsterRuntime":
        raise RuntimeError("Legacy macOS SDK flat compatibility changed")
    reject(lambda: export("LegacyOptions.zip", bundle_id="com.example.Game"))
    if list(root.glob(".aster-export-*")):
        raise RuntimeError("Application export retained staging data")
    print("Application layout, plist options, Unicode, deterministic output, SDK binding, tampering and legacy compatibility passed")


if __name__ == "__main__":
    main()
