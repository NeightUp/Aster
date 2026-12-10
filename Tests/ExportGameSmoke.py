"""Export and launch a real game from its archive without a scene argument."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import uuid
import zipfile


def run(command, **options):
    try:
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", errors="replace", **options)
    except subprocess.TimeoutExpired as error:
        def decoded(value):
            return value.decode("utf-8", errors="replace") if isinstance(value, bytes) else value or ""
        raise RuntimeError(f"Command timed out: {command}\n{decoded(error.stdout)}{decoded(error.stderr)}") from error
    if result.returncode:
        raise RuntimeError(f"Command failed ({result.returncode}): {command}\n{result.stdout}{result.stderr}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("cmake", "build", "scene_tool", "project", "recipe", "scratch"):
        parser.add_argument(argument, type=Path)
    parser.add_argument("--config", default="Release")
    parser.add_argument("--require-validation", action="store_true")
    parser.add_argument("--loader-only", action="store_true")
    parser.add_argument("--container-image", help="Run the game in a prebuilt Linux runtime-only Docker image")
    args = parser.parse_args()
    if args.loader_only and args.require_validation:
        parser.error("Loader-only checks do not perform GPU validation")
    if args.container_image and (sys.platform != "linux" or args.loader_only):
        parser.error("Container checks require a Linux game and full game smoke mode")
    root = args.scratch.resolve() / str(uuid.uuid4())
    root.mkdir(parents=True)
    sdk = root / "sdk"
    run([str(args.cmake.resolve()), "--install", str(args.build.resolve()), "--config", args.config,
         "--prefix", str(sdk), "--component", "AsterRuntime"], timeout=30)
    exporter = Path(__file__).resolve().parents[1] / "tools" / "ExportGame.py"
    archive = root / "Game.zip"
    environment = os.environ.copy()
    environment["PATH"] = str(Path(environment["SYSTEMROOT"]) / "System32") if os.name == "nt" else "/usr/bin:/bin"
    run([sys.executable, str(exporter), "create", "--scene-tool", str(args.scene_tool.resolve()),
         "--runtime-install", str(sdk), "--project", str(args.project.resolve()), "--recipe", str(args.recipe.resolve()),
         "--output", str(archive)], env=environment, timeout=120)
    run([sys.executable, str(exporter), "verify", str(archive)], env=environment, timeout=60)
    game = root / "extracted-\u00e9-\u4e2d\u6587"
    with zipfile.ZipFile(archive) as package:
        manifest = json.loads(package.read("AsterManifest.json"))
        package.extractall(game)
    executable = game / manifest["runtime"]
    executable.chmod(0o755)
    unrelated = root / "unrelated-working-directory"
    unrelated.mkdir()
    command = [str(executable), "--loader-test"] if args.loader_only else [str(executable), "--smoke", "--silent-audio"]
    if args.require_validation:
        command.append("--require-validation")
    container_name = "aster-validation-" + uuid.uuid4().hex if args.container_image else None
    if container_name:
        command = ["docker", "run", "--init", "--rm", "--name", container_name, "--network", "none", "--read-only",
                   "--tmpfs", "/tmp:rw,exec,mode=1777", "--user", "65534:65534",
                   "--mount", f"type=bind,src={game},dst=/game,readonly", "--workdir", "/tmp",
                   args.container_image, "/game/" + manifest["runtime"], *command[1:]]
    try:
        result = run(command, cwd=unrelated, env=environment, timeout=90 if args.container_image else 45)
    finally:
        if container_name:
            try:
                subprocess.run(["docker", "rm", "--force", container_name], capture_output=True,
                               env=environment, timeout=15)
            except (OSError, subprocess.TimeoutExpired) as error:
                print("Container cleanup could not complete:", error, file=sys.stderr)
    if args.loader_only:
        if "Vulkan loader version " not in result.stdout:
            raise RuntimeError("Packaged loader check did not complete: " + result.stdout + result.stderr)
    elif "Presented 8 frames" not in result.stdout or "Updated 1 script instances" not in result.stdout:
        raise RuntimeError("Packaged startup did not run the game: " + result.stdout + result.stderr)
    if not args.loader_only and not args.container_image:
        starter = root / "Scene-\u00e9-\u4e2d\u6587"
        run([str(args.scene_tool.resolve()), "create-project", str(starter), "Unicode startup \u4e2d\u6587"],
            env=environment, timeout=15)
        explicit = [str(executable), "--smoke", "--silent-audio", "--scene", str(starter / "Main.aster.json")]
        if args.require_validation:
            explicit.append("--require-validation")
        result = run(explicit, cwd=unrelated, env=environment, timeout=45)
        if "Presented 8 frames" not in result.stdout:
            raise RuntimeError("Explicit Unicode scene startup failed: " + result.stdout + result.stderr)
    print("Verified exported", "loader (no GPU test)" if args.loader_only else "game", "from an unrelated working directory:", archive)


if __name__ == "__main__":
    main()
