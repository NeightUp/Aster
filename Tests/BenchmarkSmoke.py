"""Check benchmark argument rejection or explicit native scene measurements."""
import argparse
import json
import math
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--scene", type=Path)
    parser.add_argument("--arguments-only", action="store_true")
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    if args.arguments_only and (args.scene or args.require_validation):
        parser.error("Argument-only checks do not load a scene or validate graphics")
    if not args.arguments_only and not args.scene:
        parser.error("A scene is required for the explicit GPU benchmark check")
    executable = str(args.executable.resolve())
    if args.arguments_only:
        cases = [["--benchmark-frames"], *[["--benchmark-frames", value] for value in
                 ("0", "3601", "4294967296", "-1", "+2", " 2", "", "1.5", "invalid")],
                 ["--benchmark-frames", "1", "--benchmark-frames", "2"],
                 *[["--benchmark-frames", "1", mode] for mode in ("--smoke", "--gpu-test", "--loader-test")]]
        for case in cases:
            result = subprocess.run([executable, *case], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=10)
            if result.returncode != 1 or "benchmark" not in result.stderr.lower() or "Vulkan device:" in result.stdout:
                raise RuntimeError(f"Benchmark argument preflight failed: {case}: {result.returncode}: {result.stdout}{result.stderr}")
        print("Benchmark arguments rejected before graphics startup:", len(cases), "cases")
        return
    original = args.scene.read_bytes()
    command = [executable, "--benchmark-frames", "32", "--scene", str(args.scene.resolve())]
    if args.require_validation:
        command.append("--require-validation")
    try:
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=75)
    except subprocess.TimeoutExpired as error:
        def decoded(value):
            return value.decode("utf-8", errors="replace") if isinstance(value, bytes) else value or ""
        raise RuntimeError("Native benchmark timed out: " + decoded(error.stdout) + decoded(error.stderr)) from error
    diagnostics = ("NVRHI:", "Vulkan:", "Validation Error", "VUID-", "Vulkan shutdown:", "Interrupted graphics recording cleanup:", "Aster: ")
    if result.returncode or any(text in result.stderr for text in diagnostics):
        raise RuntimeError(f"Native benchmark failed ({result.returncode}): {result.stdout}{result.stderr}")
    reports = [json.loads(line.removeprefix("Benchmark: ")) for line in result.stdout.splitlines() if line.startswith("Benchmark: ")]
    if len(reports) != 1:
        raise RuntimeError("Expected exactly one completed benchmark report: " + result.stdout)
    report = reports[0]
    if (report["format"] != "aster.benchmark" or report["version"] != 1 or report["samples"] != 32
            or report["warmupFrames"] != 16 or report["width"] <= 0 or report["height"] <= 0
            or report["timing"] != "cpu-wall" or report["simulation"] != "fixed-step-per-attempt" or report["audio"] != "offline"
            or report["validation"]["nvrhi"] is not True or (args.require_validation and report["validation"]["khronos"] is not True)):
        raise RuntimeError("Unexpected benchmark metadata: " + str(report))
    for name in ("frame", "poll", "update", "present"):
        metric = report[name]
        if set(metric) != {"minMs", "meanMs", "p50Ms", "p95Ms", "maxMs"} or any(not math.isfinite(value) or value < 0 for value in metric.values()):
            raise RuntimeError("Invalid benchmark timing statistics")
        if not (metric["minMs"] <= metric["meanMs"] <= metric["maxMs"] and
                metric["minMs"] <= metric["p50Ms"] <= metric["p95Ms"] <= metric["maxMs"]):
            raise RuntimeError("Inconsistent benchmark timing order")
    if not math.isclose(report["frame"]["meanMs"], sum(report[key]["meanMs"] for key in ("poll", "update", "present")), rel_tol=1e-7, abs_tol=1e-6):
        raise RuntimeError("Benchmark phases do not cover the recorded frame")
    if ("Presented 48 frames" not in result.stdout or report["simulationSteps"] != 48 + report["deferredFrames"]
            or "Mixed audio peak " not in result.stdout or args.scene.read_bytes() != original):
        raise RuntimeError("Benchmark did not preserve fixed-step/offline/source behavior: " + result.stdout)
    print("Native benchmark warmup, timing report, fixed steps, offline audio and unchanged scene passed")
    if result.stderr:
        print("Native runtime notices:", result.stderr)
    print(json.dumps(report, sort_keys=True))


if __name__ == "__main__":
    main()
