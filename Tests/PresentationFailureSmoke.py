"""Check presentation recovery, including diagnostics emitted during teardown."""
import argparse
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    command = [str(args.executable.resolve())]
    if args.require_validation:
        command.append("--require-validation")
    try:
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=45)
    except subprocess.TimeoutExpired as error:
        def decoded(value):
            return value.decode("utf-8", errors="replace") if isinstance(value, bytes) else value or ""
        raise RuntimeError("Presentation recovery timed out: " + decoded(error.stdout) + decoded(error.stderr)) from error
    output = result.stdout + result.stderr
    diagnostics = ("NVRHI:", "Vulkan:", "Validation Error", "VUID-", "Vulkan shutdown:",
                   "Interrupted graphics recording cleanup:")
    if result.returncode or "context recreation passed" not in result.stdout or any(text in output for text in diagnostics):
        raise RuntimeError(f"Presentation recovery/teardown check failed ({result.returncode}): " + output)
    print(result.stdout, end="")


if __name__ == "__main__":
    main()
