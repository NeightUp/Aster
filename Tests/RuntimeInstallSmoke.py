"""Install only the runtime component and exercise it outside the build tree."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import uuid


def run(command, **options):
    result = subprocess.run(command, capture_output=True, text=True, **options)
    if result.returncode:
        raise RuntimeError(f"Command failed ({result.returncode}): {command}\n{result.stdout}{result.stderr}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cmake", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("scene", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--config", default="Release")
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    root = args.scratch.resolve() / str(uuid.uuid4())
    run([str(args.cmake.resolve()), "--install", str(args.build.resolve()),
                    "--config", args.config, "--prefix", str(root), "--component", "AsterRuntime"],
        timeout=30)
    executable = root / "bin" / ("AsterRuntime.exe" if os.name == "nt" else "AsterRuntime")
    info = json.loads((root / "AsterRuntimeInfo.json").read_text(encoding="utf-8"))
    expected = {executable} | {root / "bin" / library["path"] for library in info.get("nativeLibraries", [])}
    if not executable.is_file() or set((root / "bin").iterdir()) != expected:
        raise RuntimeError("Runtime installation missing or contains unexpected executables")
    if (root / "EditorResources").exists() or (root / "bin" / "EditorResources").exists():
        raise RuntimeError("Runtime installation contains editor font resources")
    for notice in ("GLFW.txt", "Jolt.txt", "Lua.txt", "miniaudio.txt", "LLVM.txt", "MinGW-w64-runtime.txt"):
        if not (root / "notices" / "licenses" / notice).is_file():
            raise RuntimeError("Missing runtime notice: " + notice)
    environment = os.environ.copy()
    environment["PATH"] = str(Path(environment["SYSTEMROOT"]) / "System32") if os.name == "nt" else "/usr/bin:/bin"
    command = [str(executable), "--smoke", "--silent-audio", "--scene", str(args.scene.resolve())]
    if args.require_validation:
        command.append("--require-validation")
    result = run(command, cwd=root, env=environment, timeout=45)
    if "Presented 8 frames" not in result.stdout or "Updated 1 script instances" not in result.stdout:
        raise RuntimeError("Installed runtime smoke did not complete: " + result.stdout + result.stderr)
    print("Runtime-only installation, retained notices and isolated execution passed:", root)


if __name__ == "__main__":
    main()
