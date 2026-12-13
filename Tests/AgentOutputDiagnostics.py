"""Require late graphics-output rejection after a real editor exits successfully."""
import argparse
import contextlib
import io
from pathlib import Path
import subprocess
import sys
import uuid

import AgentEditorSmoke


class OutputTail:
    def __init__(self, stream, line):
        self.stream, self.line = stream, line

    def __iter__(self):
        yield from self.stream
        yield self.line

    def close(self):
        self.stream.close()


def probe(executable, scratch, label, line, must_reject, require_validation):
    original_popen, original_arguments = subprocess.Popen, sys.argv
    processes = []
    captured = io.StringIO()

    def launch(*arguments, **options):
        process = original_popen(*arguments, **options)
        command = arguments[0] if arguments else options["args"]
        # Intercept only the editor. Its separate PNG-client subprocess retains
        # normal communicate/read behavior and must not receive injected output.
        if Path(command[0]).resolve() == executable:
            process.stderr = OutputTail(process.stderr, line)
            processes.append(process)
        return process

    rejected = False
    try:
        subprocess.Popen = launch
        sys.argv = ["AgentEditorSmoke.py", str(executable), str(scratch / label)]
        if require_validation:
            sys.argv.append("--require-validation")
        with contextlib.redirect_stdout(captured), contextlib.redirect_stderr(captured):
            try:
                AgentEditorSmoke.main()
            except RuntimeError as error:
                if (not must_reject or not str(error).startswith("Editor graphics/shutdown diagnostics:")
                        or "injected acceptance diagnostic" not in str(error)):
                    raise
                rejected = True
    except Exception as error:
        raise RuntimeError(f"Editor output probe {label} failed: {captured.getvalue()}") from error
    finally:
        subprocess.Popen, sys.argv = original_popen, original_arguments
        (scratch / (label + ".txt")).write_text(captured.getvalue(), encoding="utf-8")
    if (rejected != must_reject or len(processes) != 1 or processes[0].returncode != 0
            or "Exception in thread" in captured.getvalue() or "Traceback" in captured.getvalue()):
        raise RuntimeError(f"Editor output probe {label} did not preserve a successful native exit: {captured.getvalue()}")
    print(f"Real editor exit 0: {label} output after EOF {'rejected' if rejected else 'accepted'}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    scratch = args.scratch.resolve() / str(uuid.uuid4())
    scratch.mkdir(parents=True)
    probe(args.executable.resolve(), scratch, "graphics",
          "Vulkan shutdown: injected acceptance diagnostic after EOF\n", True, args.require_validation)
    probe(args.executable.resolve(), scratch, "notice",
          "Native platform notice after EOF\n", False, args.require_validation)


if __name__ == "__main__":
    main()
