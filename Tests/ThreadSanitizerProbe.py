"""Require a real TSan race diagnostic, rather than accepting a broken runtime."""
import os
from pathlib import Path
import subprocess
import sys

environment = os.environ.copy()
environment["TSAN_OPTIONS"] = "halt_on_error=1 exitcode=66"
result = subprocess.run([str(Path(sys.argv[1]).resolve())], env=environment,
                        stdin=subprocess.DEVNULL, capture_output=True, text=True,
                        encoding="utf-8", errors="replace", timeout=30)
if result.returncode != 66 or "ThreadSanitizer: data race" not in result.stderr:
    raise RuntimeError(f"TSan did not detect the deliberate probe race (exit {result.returncode}):\n"
                       + result.stderr[-16384:])
print("ThreadSanitizer detected the standalone deliberate race")
