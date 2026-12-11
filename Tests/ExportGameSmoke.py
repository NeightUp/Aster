"""Export and launch a real game from its archive without a scene argument."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import uuid
import zipfile


def run(command, **options):
    if os.name == "nt" and Path(command[0]).is_absolute():
        # Explicit lpApplicationName avoids the command-line module-name limit.
        options.setdefault("executable", command[0])
    try:
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", errors="replace", **options)
    except subprocess.TimeoutExpired as error:
        def decoded(value):
            return value.decode("utf-8", errors="replace") if isinstance(value, bytes) else value or ""
        raise RuntimeError(f"Command timed out: {command}\n{decoded(error.stdout)}{decoded(error.stderr)}") from error
    if result.returncode:
        raise RuntimeError(f"Command failed ({result.returncode}): {command}\n{result.stdout}{result.stderr}")
    return result


def prepare_adhoc_application(executable, root):
    """Copy an already verified application; never modify its SDK-bound archive."""
    application = executable.parents[2]
    signed = root / "ad-hoc-\u00e9-\u4e2d\u6587.app"
    shutil.copytree(application, signed)
    contents = signed / "Contents"
    for library in sorted((contents / "Frameworks").iterdir()):
        run(["/usr/bin/codesign", "--force", "--sign", "-", "--timestamp=none", str(library)], timeout=30)
    # Sign nested libraries individually, then the outer application. --deep
    # belongs on verification, not on signing commands.
    run(["/usr/bin/codesign", "--force", "--sign", "-", "--timestamp=none", str(signed)], timeout=30)
    check_resource_seal(signed)
    return contents / "MacOS" / executable.name


def check_resource_seal(application):
    verify = ["/usr/bin/codesign", "--verify", "--deep", "--strict", str(application)]
    run(verify, timeout=30)
    metadata = application / "Contents" / "Resources" / "AsterGame.json"
    original = metadata.read_bytes()
    try:
        metadata.write_bytes(original + b"\n")
        rejected = subprocess.run(verify, capture_output=True, timeout=30)
        if rejected.returncode != 1:
            raise RuntimeError(f"Expected a sealed-resource signature rejection, got {rejected.returncode}: "
                               + rejected.stderr.decode("utf-8", errors="replace"))
    finally:
        metadata.write_bytes(original)
    run(verify, timeout=30)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("cmake", "build", "scene_tool", "project", "recipe", "scratch"):
        parser.add_argument(argument, type=Path)
    parser.add_argument("--config", default="Release")
    parser.add_argument("--require-validation", action="store_true")
    parser.add_argument("--loader-only", action="store_true")
    parser.add_argument("--package-only", action="store_true", help="Validate the archive without launching a runtime")
    parser.add_argument("--adhoc-sign", action="store_true", help="Check a disposable macOS ad-hoc signed application")
    parser.add_argument("--signed-package", action="store_true", help="Export and check a version-3 ad-hoc signed macOS ZIP")
    parser.add_argument("--deep-paths", action="store_true", help="Exercise Windows runtime file I/O beyond MAX_PATH")
    parser.add_argument("--container-image", help="Run the game in a prebuilt Linux runtime-only Docker image")
    args = parser.parse_args(argv)
    if args.adhoc_sign and (sys.platform != "darwin" or args.package_only):
        parser.error("Ad-hoc signing checks require macOS and an application launch")
    if args.signed_package and (sys.platform != "darwin" or args.adhoc_sign):
        parser.error("Signed-package checks require macOS and cannot combine with disposable-copy signing")
    if args.loader_only and args.require_validation:
        parser.error("Loader-only checks do not perform GPU validation")
    if args.package_only and (args.loader_only or args.require_validation or args.container_image or args.deep_paths):
        parser.error("Package-only checks do not launch a loader, GPU or container")
    if args.container_image and (sys.platform != "linux" or args.loader_only):
        parser.error("Container checks require a Linux game and full game smoke mode")
    if args.deep_paths:
        if os.name != "nt":
            parser.error("Deep-path application checks target Windows")
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Control\FileSystem") as key:
            if winreg.QueryValueEx(key, "LongPathsEnabled")[0] != 1:
                raise RuntimeError("Explicit deep-path GPU check requires Windows LongPathsEnabled")
    root = args.scratch.resolve() / str(uuid.uuid4())
    root.mkdir(parents=True)
    sdk = root / "sdk"
    run([str(args.cmake.resolve()), "--install", str(args.build.resolve()), "--config", args.config,
         "--prefix", str(sdk), "--component", "AsterRuntime"], timeout=30)
    exporter = Path(__file__).resolve().parents[1] / "tools" / "ExportGame.py"
    archive = root / "Game.zip"
    environment = os.environ.copy()
    environment["PATH"] = str(Path(environment["SYSTEMROOT"]) / "System32") if os.name == "nt" else "/usr/bin:/bin"
    project, recipe = args.project.resolve(), args.recipe.resolve()
    if args.deep_paths:
        # Build a real package whose start scene is deeply nested, retaining a
        # short executable pathname for the Windows Vulkan provider constraint.
        specification = importlib.util.spec_from_file_location("aster_export", exporter)
        module = importlib.util.module_from_spec(specification)
        specification.loader.exec_module(module)
        plan = module.engine_plan(args.scene_tool.resolve(), project, recipe)
        source = root / "deep-source"
        source.mkdir()
        for name in plan["files"]:
            target = source / module.relative_path(name)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(project.parent / module.relative_path(name), target)
        start = source / "Nested"
        while len(str(start)) < 320:
            start /= "Deep-\u4e2d\u6587-" + "a" * 60
        start /= "Main.aster.json"
        start.parent.mkdir(parents=True)
        shutil.copyfile(source / module.relative_path(plan["startScene"]), start)
        recipe_bytes = recipe.read_bytes()
        project, recipe = source / "Game.asterproject", source / "Game.asterexport"
        project.write_text(json.dumps({"format": "aster.project", "version": 1, "name": plan["name"],
                                      "startScene": start.relative_to(source).as_posix()}), encoding="utf-8")
        recipe.write_bytes(recipe_bytes)
    create = [sys.executable, str(exporter), "create", "--scene-tool", str(args.scene_tool.resolve()),
         "--runtime-install", str(sdk), "--project", str(project), "--recipe", str(recipe),
         "--output", str(archive)]
    if args.signed_package:
        create += ["--macos-sign-identity", "-"]
    run(create, env=environment, timeout=120)
    verify = [sys.executable, str(exporter), "verify", str(archive)]
    if args.signed_package:
        verify.append("--native-signature")
    run(verify, env=environment, timeout=60)
    if args.package_only:
        print("Verified exported archive (runtime not launched):", archive)
        return
    game = root / "extracted-\u00e9-\u4e2d\u6587"
    with zipfile.ZipFile(archive) as package:
        manifest = json.loads(package.read("AsterManifest.json"))
        package.extractall(game)
    executable = game / manifest["runtime"]
    executable.chmod(0o755)
    if args.signed_package:
        if manifest["version"] != 3:
            raise RuntimeError("Signed export did not produce a version-3 archive")
        check_resource_seal(executable.parents[2])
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
    if sys.platform == "darwin" and manifest["version"] not in (2, 3):
        raise RuntimeError("Installed macOS SDK did not export an application bundle")
    if sys.platform == "darwin":
        if args.adhoc_sign:
            executable = prepare_adhoc_application(executable, root)
            command = [str(executable), *command[1:]]
            signed_result = run(command, cwd=unrelated, env=environment, timeout=45)
            marker = "Vulkan loader version " if args.loader_only else "Presented 8 frames"
            if marker not in signed_result.stdout or (not args.loader_only and "Updated 1 script instances" not in signed_result.stdout):
                raise RuntimeError("Ad-hoc signed startup did not complete: " + signed_result.stdout + signed_result.stderr)
        # Launch the exact extracted application through LaunchServices as well.
        # open's exit code is not the game's exit code: require its own completion
        # markers from separate logs, in addition to the direct launch above.
        stdout_log, stderr_log = root / "application.stdout", root / "application.stderr"
        stdout_log.touch(exist_ok=False)
        stderr_log.touch(exist_ok=False)
        application = executable.parents[2]
        try:
            run(["/usr/bin/open", "-W", "-n", "--stdout", str(stdout_log), "--stderr", str(stderr_log),
                 "-a", str(application), "--args", *command[1:]],
                cwd=unrelated, env=environment, timeout=45)
        finally:
            # open is a launcher, not the application parent. A timeout must also
            # terminate the owned game; anchor its unique extraction path so no
            # other runtime instance or user application can match this cleanup.
            # Escape extended-regex metacharacters, leaving spaces literal.
            pattern = "^" + "".join("\\" + c if c in r"\.^$|?*+()[]{}" else c for c in str(executable)) + "( |$)"
            cleanup = subprocess.run(["/usr/bin/pkill", "-KILL", "-f", pattern],
                                     capture_output=True, env=environment, timeout=10)
            if cleanup.returncode not in (0, 1):
                raise RuntimeError("Application cleanup failed: " + cleanup.stderr.decode("utf-8", errors="replace"))
        def read_log(path):
            with path.open("rb") as stream:
                data = stream.read(4 * 1024 * 1024 + 1)
            if len(data) > 4 * 1024 * 1024:
                raise RuntimeError("Application launch log exceeds limit")
            return data.decode("utf-8", errors="replace")
        launched_stdout, launched_stderr = read_log(stdout_log), read_log(stderr_log)
        marker = "Vulkan loader version " if args.loader_only else "Presented 8 frames"
        if marker not in launched_stdout or "Aster: " in launched_stderr or (not args.loader_only and "Updated 1 script instances" not in launched_stdout):
            raise RuntimeError("LaunchServices startup did not complete: " + launched_stdout + launched_stderr)
        if args.adhoc_sign:
            run([sys.executable, str(exporter), "verify", str(archive)], env=environment, timeout=60)
            print("Ad-hoc signature, sealed-resource rejection, direct and LaunchServices startup passed")
        if args.signed_package:
            run(verify, env=environment, timeout=60)
            run(["/usr/bin/codesign", "--verify", "--deep", "--strict", str(application)], timeout=30)
            print("Signed version-3 archive, sealed-resource rejection, direct and LaunchServices startup passed")
    if not args.container_image and manifest["version"] == 1:
        # Exercise the native layout adapter on flat-package hosts as well.
        # All hosts exercise resource bootstrap; macOS also loads Frameworks.
        # This is a local fixture, not a signed/LaunchServices distribution.
        contents = root / "Runtime-layout-\u00e9-\u4e2d\u6587.app" / "Contents"
        for directory in ("MacOS", "Resources", "Frameworks"):
            (contents / directory).mkdir(parents=True, exist_ok=True)
        bundled_executable = contents / "MacOS" / executable.name
        shutil.copy2(executable, bundled_executable)
        for name in ("AsterGame.json", "AsterRuntimeInfo.json"):
            shutil.copy2(game / name, contents / "Resources" / name)
        for name in ("Content", "notices"):
            shutil.copytree(game / name, contents / "Resources" / name)
        runtime_info = json.loads((game / "AsterRuntimeInfo.json").read_text(encoding="utf-8"))
        for library in runtime_info.get("nativeLibraries", []):
            shutil.copy2(game / library["path"], contents / "Frameworks" / library["path"])
        (contents / "Info.plist").write_bytes(plistlib.dumps({
            "CFBundleExecutable": executable.name, "CFBundlePackageType": "APPL",
            "CFBundleIdentifier": "org.example.aster.layoutcheck"}))
        bundle_command = [str(bundled_executable), "--loader-test"] if args.loader_only else [
            str(bundled_executable), "--smoke", "--silent-audio"]
        if args.require_validation:
            bundle_command.append("--require-validation")
        bundled = run(bundle_command, cwd=unrelated, env=environment, timeout=45)
        marker = "Vulkan loader version " if args.loader_only else "Presented 8 frames"
        if marker not in bundled.stdout or (not args.loader_only and "Updated 1 script instances" not in bundled.stdout):
            raise RuntimeError("Application layout startup failed: " + bundled.stdout + bundled.stderr)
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
