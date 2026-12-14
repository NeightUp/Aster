"""Check GUI entry-point diagnostics/redirection and explicit console smoke."""
import argparse
import ctypes
import os
from pathlib import Path
import struct
import subprocess
import sys
import uuid

from AgentEditorSmoke import is_graphics_diagnostic


def partial_console(executable, root, smoke):
    import msvcrt
    # Detach only this disposable worker; never close/hide its parent's console.
    ctypes.windll.kernel32.FreeConsole()
    assert ctypes.windll.kernel32.GetConsoleCP() == 0, "Console worker must start detached"
    read_fd, write_fd = os.pipe()
    process = None
    try:
        os.set_inheritable(write_fd, True)
        info = subprocess.STARTUPINFO()
        info.dwFlags |= subprocess.STARTF_USESTDHANDLES
        info.hStdInput, info.hStdOutput, info.hStdError = 0, 0, 0
        handle = msvcrt.get_osfhandle(write_fd)
        if smoke:
            info.hStdOutput = handle
        else:
            info.hStdError = handle
        info.lpAttributeList = {"handle_list": [handle]}
        # The detached worker has no parent console. Only one stream is inherited,
        # requiring allocation/binding while retaining that exact pipe. The error
        # variant also runs on MSVC CI hosts without Vulkan/display requirements.
        options = ["--smoke", "--no-layout"] if smoke else ["--invalid-test-option"]
        process = subprocess.Popen([str(executable), "--console"] + options,
                                   cwd=root, startupinfo=info, close_fds=True,
                                   creationflags=subprocess.DETACHED_PROCESS)
    finally:
        os.close(write_fd)
        if process is None:
            os.close(read_fd)
    try:
        with os.fdopen(read_fd, "rb") as stream:
            try:
                process.wait(timeout=45)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait(timeout=5)
            output = stream.read(65537)
        assert process.returncode == (0 if smoke else 1) and len(output) <= 65536, (process.returncode, repr(output))
        text = output.decode("utf-8")
        assert ("Aster editor closed cleanly" in text.splitlines() if smoke
                else text.startswith("Usage: AsterEditor ")), repr(output)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait(timeout=5)
    print("Allocated console retained the inherited diagnostic pipe")


def run_worker(executable, root, smoke):
    command = [sys.executable, str(Path(__file__).resolve()), str(executable),
               str(root / "allocated-console"), "--console-worker"]
    if smoke:
        command.append("--smoke")
    worker = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True,
                            encoding="utf-8", creationflags=subprocess.CREATE_NO_WINDOW, timeout=60)
    assert worker.returncode == 0, (worker.returncode, worker.stdout, worker.stderr)
    assert "Allocated console retained the inherited diagnostic pipe" in worker.stdout


def windows_resources(executable):
    data = executable.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    assert data[pe:pe + 4] == b"PE\0\0"
    assert struct.unpack_from("<H", data, pe + 24 + 68)[0] == 2, "Editor must use Windows GUI subsystem"
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.LoadLibraryExW.argtypes = [ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_ulong]
    kernel.LoadLibraryExW.restype = ctypes.c_void_p
    kernel.FindResourceW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]
    kernel.FindResourceW.restype = ctypes.c_void_p
    kernel.LoadResource.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    kernel.LoadResource.restype = ctypes.c_void_p
    kernel.LockResource.argtypes = [ctypes.c_void_p]
    kernel.LockResource.restype = ctypes.c_void_p
    kernel.SizeofResource.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    kernel.SizeofResource.restype = ctypes.c_ulong
    kernel.FreeLibrary.argtypes = [ctypes.c_void_p]
    kernel.FreeLibrary.restype = ctypes.c_int
    # Data-only resource mapping: no executable initialization or window interaction.
    module = kernel.LoadLibraryExW(str(executable), None, 2)
    if not module:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        resource = kernel.FindResourceW(module, 101, 14)  # Stable editor RT_GROUP_ICON.
        assert resource
        size = kernel.SizeofResource(module, resource)
        assert 6 <= size <= 65536
        group = kernel.LockResource(kernel.LoadResource(module, resource))
        assert group
        payload = ctypes.string_at(group, size)
        assert struct.unpack_from("<HHH", payload) == (0, 1, 9)
    finally:
        assert kernel.FreeLibrary(module)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--smoke", action="store_true")
    parser.add_argument("--console-worker", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    executable = args.executable.resolve()
    root = args.scratch.resolve() / str(uuid.uuid4()) / "Editor 工作目录"
    root.mkdir(parents=True)
    if args.console_worker:
        partial_console(executable, root, args.smoke)
        return
    if not args.smoke:
        if sys.platform == "win32":
            windows_resources(executable)
        for console in (False, True):
            command = [str(executable)] + (["--console"] if console else []) + ["--invalid-test-option"]
            process = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, cwd=root,
                                     encoding="utf-8", errors="strict", timeout=30)
            assert process.returncode == 1 and process.stdout == "" and process.stderr.startswith("Usage: AsterEditor ")
            assert "--console" in process.stderr
            suppressed = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                        stderr=subprocess.DEVNULL, cwd=root, timeout=30)
            assert suppressed.returncode == 1  # NUL redirection must not open a modal dialog.
            for capture_error in (False, True):
                path = root / f"redirect-{console}-{capture_error}.txt"
                with path.open("wb") as stream:
                    process = subprocess.run(command, stdin=subprocess.DEVNULL, cwd=root,
                                             stdout=subprocess.PIPE if capture_error else stream,
                                             stderr=stream if capture_error else subprocess.PIPE,
                                             timeout=30)
                error = path.read_bytes() if capture_error else process.stderr
                output = process.stdout if capture_error else path.read_bytes()
                assert process.returncode == 1 and output == b"" and error.startswith(b"Usage: AsterEditor ")
        if sys.platform == "win32":
            run_worker(executable, root, False)
        print("Editor GUI entry point, icon resources and redirected diagnostics passed")
        return
    command = [str(executable), "--console", "--smoke", "--no-layout"]
    if args.require_validation:
        command.append("--require-validation")
    process = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, cwd=root,
                             encoding="utf-8", errors="strict", timeout=60)
    (root / "stdout.txt").write_text(process.stdout, encoding="utf-8")
    (root / "stderr.txt").write_text(process.stderr, encoding="utf-8")
    assert process.returncode == 0 and "Aster editor closed cleanly\n" in process.stdout, (process.returncode, process.stdout, process.stderr)
    assert not any(is_graphics_diagnostic(line) for line in (process.stdout + process.stderr).splitlines())
    if sys.platform == "win32":
        run_worker(executable, root, True)
    print("Explicit console smoke retained output through successful native shutdown")


if __name__ == "__main__":
    main()
