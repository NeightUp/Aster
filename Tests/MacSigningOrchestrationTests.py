"""Portable copy/rollback checks; native codesign validity is tested only on macOS."""
from pathlib import Path
import subprocess
import tempfile
from unittest.mock import patch
import ExportGameSmoke as smoke


def check(value):
    if not value:
        raise RuntimeError("Ad-hoc signing orchestration check failed")


def main():
    with tempfile.TemporaryDirectory(prefix="aster-signing-") as temporary:
        root = Path(temporary)
        application = root / "Original.app"
        contents = application / "Contents"
        for directory in ("MacOS", "Resources", "Frameworks"):
            (contents / directory).mkdir(parents=True)
        executable = contents / "MacOS" / "AsterRuntime"
        executable.write_bytes(b"opaque runtime, never executed")
        (contents / "Frameworks" / "libMoltenVK.dylib").write_bytes(b"opaque library, never loaded")
        metadata = b'{"name":"Owned game"}\n'
        (contents / "Resources" / "AsterGame.json").write_bytes(metadata)
        original = {path.relative_to(application): path.read_bytes() for path in application.rglob("*") if path.is_file()}
        calls = []

        def recorded(command, **options):
            check(options.get("timeout") == 30)
            calls.append(command)
            check(command[0] == "/usr/bin/codesign")
            check(Path(command[-1]).is_relative_to(root / "success"))
            if "--sign" in command:
                check("--deep" not in command and command[command.index("--sign") + 1] == "-")

        def reject_changed(command, **options):
            path = Path(command[-1]) / "Contents" / "Resources" / "AsterGame.json"
            check(path.read_bytes() == metadata + b"\n")
            check(options.get("timeout") == 30 and options.get("capture_output"))
            return subprocess.CompletedProcess(command, 1, b"", b"sealed resource invalid")

        output = root / "success"
        output.mkdir()
        with patch.object(smoke, "run", recorded), patch.object(smoke.subprocess, "run", reject_changed):
            signed = smoke.prepare_adhoc_application(executable, output)
        check(signed.read_bytes() == executable.read_bytes() and signed != executable)
        check(len(calls) == 4 and Path(calls[0][-1]).name == "libMoltenVK.dylib")
        check(Path(calls[1][-1]).suffix == ".app" and all("--verify" in call for call in calls[2:]))
        check((signed.parents[1] / "Resources" / "AsterGame.json").read_bytes() == metadata)
        try:
            smoke.prepare_adhoc_application(executable, output)
        except FileExistsError:
            pass
        else:
            raise RuntimeError("Existing signed-copy destination was overwritten")
        # Failure or timeout during the deliberate mutation must still restore
        # the copied metadata and leave the original application untouched.
        for index, failure in enumerate((subprocess.TimeoutExpired("codesign", 30), RuntimeError("launch failed"))):
            output = root / f"failure-{index}"
            output.mkdir()
            with patch.object(smoke, "run"), patch.object(smoke.subprocess, "run", side_effect=failure):
                try:
                    smoke.prepare_adhoc_application(executable, output)
                except (subprocess.TimeoutExpired, RuntimeError):
                    pass
                else:
                    raise RuntimeError("Expected signing-check failure")
            check(next(output.rglob("AsterGame.json")).read_bytes() == metadata)
        for code in (0, 2):
            output = root / f"unexpected-{code}"
            output.mkdir()
            result = subprocess.CompletedProcess("codesign", code, b"", b"unexpected verifier outcome")
            with patch.object(smoke, "run"), patch.object(smoke.subprocess, "run", return_value=result):
                try:
                    smoke.prepare_adhoc_application(executable, output)
                except RuntimeError:
                    pass
                else:
                    raise RuntimeError("Unexpected verifier outcome was accepted as tamper detection")
            check(next(output.rglob("AsterGame.json")).read_bytes() == metadata)
        check(original == {path.relative_to(application): path.read_bytes() for path in application.rglob("*") if path.is_file()})
        print("Signing copy ownership, command ordering and tamper-check rollback passed (no native signing)")


if __name__ == "__main__":
    main()
