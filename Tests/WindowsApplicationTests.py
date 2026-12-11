"""Inspect native manifests and validate/export deep Windows project paths."""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import winreg
import xml.etree.ElementTree as ET


def check_manifest(path):
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.LoadLibraryExW.argtypes = [wintypes.LPCWSTR, wintypes.HANDLE, wintypes.DWORD]
    kernel.LoadLibraryExW.restype = wintypes.HMODULE
    kernel.FindResourceW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p]
    kernel.FindResourceW.restype = wintypes.HANDLE
    kernel.SizeofResource.argtypes = [wintypes.HMODULE, wintypes.HANDLE]
    kernel.SizeofResource.restype = wintypes.DWORD
    kernel.LoadResource.argtypes = [wintypes.HMODULE, wintypes.HANDLE]
    kernel.LoadResource.restype = wintypes.HANDLE
    kernel.LockResource.argtypes = [wintypes.HANDLE]
    kernel.LockResource.restype = ctypes.c_void_p
    kernel.FreeLibrary.argtypes = [wintypes.HMODULE]
    kernel.FreeLibrary.restype = wintypes.BOOL
    # Read resources without resolving dependencies or executing application code.
    module = kernel.LoadLibraryExW(str(path.resolve(strict=True)), None, 0x2 | 0x20)
    if not module:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        resource = kernel.FindResourceW(module, ctypes.c_void_p(1), ctypes.c_void_p(24))
        size = kernel.SizeofResource(module, resource) if resource else 0
        if not 0 < size <= 65536:
            raise RuntimeError("Missing/oversized application manifest: " + str(path))
        loaded = kernel.LoadResource(module, resource)
        data = kernel.LockResource(loaded) if loaded else None
        if not data:
            raise ctypes.WinError(ctypes.get_last_error())
        manifest = ET.fromstring(ctypes.string_at(data, size))
        setting = manifest.find("{urn:schemas-microsoft-com:asm.v3}application/{urn:schemas-microsoft-com:asm.v3}windowsSettings/{http://schemas.microsoft.com/SMI/2016/WindowsSettings}longPathAware")
        if setting is None or setting.text != "true":
            raise RuntimeError("Application is not long-path aware: " + str(path))
    finally:
        if not kernel.FreeLibrary(module):
            raise ctypes.WinError(ctypes.get_last_error())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene_tool", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--applications", nargs="*", type=Path, default=[])
    parser.add_argument("--runtime", type=Path)
    args = parser.parse_args()
    for application in [args.scene_tool, *args.applications]:
        check_manifest(application)
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Control\FileSystem") as key:
            enabled = winreg.QueryValueEx(key, "LongPathsEnabled")[0]
    except OSError as error:
        print("Embedded manifests passed; OS long-path policy could not be queried; deep-path behavior explicitly skipped:", error)
        return 77
    if enabled != 1:
        print("Embedded manifests passed; Windows LongPathsEnabled is off, so deep-path behavior is explicitly skipped")
        return 77
    args.scratch.mkdir(parents=True, exist_ok=True)
    scratch = args.scratch.resolve(strict=True)
    with tempfile.TemporaryDirectory(dir=scratch) as temporary:
        root = Path(temporary).resolve(strict=True)
        if root.parent != scratch:
            raise RuntimeError("Owned scratch directory escaped its intended parent")
        project_root = root
        while len(str(project_root)) < 320:
            project_root /= "Deep-\u4e2d\u6587-" + "a" * 60
        project_root.parent.mkdir(parents=True)
        name = "Deep Windows project \u4e2d\u6587"
        created = subprocess.run([str(args.scene_tool.resolve()), "create-project", str(project_root), name],
                                 capture_output=True, timeout=20)
        if created.returncode:
            raise RuntimeError("Deep project creation failed: " + created.stderr.decode("utf-8", errors="replace"))
        project, recipe = project_root / "Game.asterproject", project_root / "Game.asterexport"
        if not Path(json.loads(created.stdout)["project"]).samefile(project):
            raise RuntimeError("Deep project identity changed")
        scene_before = (project_root / "Main.aster.json").read_bytes()
        if args.runtime:
            deep_runtime = project_root / "DeepRuntime.exe"
            shutil.copyfile(args.runtime, deep_runtime)
            rejected = subprocess.run([str(deep_runtime), "--loader-test"], executable=str(deep_runtime),
                                      capture_output=True, timeout=15, cwd=scratch)
            if rejected.returncode != 1 or b"Windows Vulkan executable path must be shorter than 260" not in rejected.stderr:
                raise RuntimeError("Deep graphics executable did not reject before loading Vulkan: " + str(rejected.returncode))
        sdk = root / "sdk"
        (sdk / "bin").mkdir(parents=True)
        (sdk / "notices").mkdir()
        binary = b"opaque runtime fixture; never executed"
        (sdk / "bin/AsterRuntime.exe").write_bytes(binary)
        (sdk / "notices/License.txt").write_text("retained notice", encoding="utf-8")
        (sdk / "AsterRuntimeInfo.json").write_text(json.dumps({"format": "aster.runtime", "version": 1,
            "gameFormatVersion": 1, "runtime": "AsterRuntime.exe", "runtimeSHA256": hashlib.sha256(binary).hexdigest()}), encoding="utf-8")
        specification = importlib.util.spec_from_file_location("aster_export", Path(__file__).resolve().parents[1] / "tools/ExportGame.py")
        exporter = importlib.util.module_from_spec(specification)
        specification.loader.exec_module(exporter)
        output = project_root / "Game.zip"
        manifest = exporter.export_game(args.scene_tool, sdk, project, recipe, output)
        if exporter.verify_package(output) != manifest or (project_root / "Main.aster.json").read_bytes() != scene_before:
            raise RuntimeError("Deep export verification or source preservation failed")
        print("Embedded manifests and actual deep-path project creation/validation/export passed; project path characters:", len(str(project)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
