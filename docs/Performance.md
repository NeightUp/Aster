# Runtime performance measurements

Run a bounded measurement against an authored scene or model:

```powershell
./build/release/AsterRuntime.exe --scene Examples/EngineValidation.aster.json --benchmark-frames 240
```

The count accepts 1–3600 measured frames. Sixteen successful presentation frames
warm the renderer first and are excluded. Benchmark mode uses one fixed simulation
tick per presentation attempt, fixed focused gameplay input with no pressed keys,
and offline audio. The source scene remains unchanged. This diagnostic mode is
mutually exclusive with --smoke, --gpu-test and --loader-test. Normal gameplay
keeps its existing real-time clock, input and audio behavior.

The final `Benchmark:` line contains version-1 `aster.benchmark` JSON. It records
sample count, framebuffer dimensions, simulation/deferred-presentation counts,
NVRHI/Khronos validation status, and four timing groups:

| Group | CPU wall interval |
| --- | --- |
| poll | Window event polling |
| update | Fixed simulation, offline mixing, renderer synchronization and camera setup |
| present | Command recording, acquisition/submission, graphics completion wait and collection |
| frame | Sum of those three adjacent intervals |

Each group reports minMs, meanMs, p50Ms, p95Ms and maxMs. Percentiles use nearest
rank: rank = ceil(percentile * sample count), with one-based ranks. Presentation
timing includes driver/display pacing and is not a GPU timestamp or an unthrottled
GPU throughput measurement. Asset startup, warmup, report generation and shutdown
are outside the measured dataset. Timing collection is inactive in normal mode.

Keep the window visible and its framebuffer size fixed during measurement.
Resizing after measurement starts rejects the run instead of mixing resolutions.
Deferred presentations are excluded from timing samples but still advance fixed
simulation; their count is reported so runs with different workloads can be
distinguished. Closing early produces an error and no completed timing report.
The five-minute collection deadline is checked between presentation calls; the
automated smoke also enforces a 75-second child-process deadline.

Compare repeated runs with the same scene, resolution, device, build configuration
and validation settings. Save the console output alongside the exact commit and
command. Numbers from different GPUs, software Vulkan or validation-layer settings
do not establish a renderer speedup. Frame pipelining remains separate work.

Runtime.FrameBenchmark tests bounded storage, warmup exclusion, statistics,
extent consistency and rejected-record recovery without graphics. The argument
preflight check requires no display/provider. Runtime.SceneBenchmark is an
explicit GPU test against EngineValidation; native Linux/macOS CI invokes the same
check. Actual device/platform results are recorded in Validation.md.

## Shared-model update comparison (Windows, 2026-12-12)

Alternating three Release runs per build on an AMD Ryzen 5 3600 (6 cores /
12 logical processors) with a GTX 1660 SUPER at 1280x720 identified a shared-model
preparation improvement. Each run used 240 samples, 16 warmup frames, NVRHI
validation, fixed input and offline audio. The original
runtime is 541915d; the changed implementation resolves each distinct authored
mesh path once per preparation call, retaining per-instance validation and fresh
path confinement/existence checks on subsequent calls.

| Scene / build (three runs) | Update mean range (ms) | Frame mean range (ms) | Frame P95 range (ms) |
| --- | --- | --- | --- |
| BlockFall before | 23.562–23.929 | 25.021–25.391 | 28.526–29.724 |
| BlockFall after | 1.128–1.157 | 16.621–16.651 | 16.945–18.238 |
| EngineValidation before | 3.213–4.072 | 16.633–16.675 | 16.892–19.282 |
| EngineValidation after | 2.266–2.345 | 16.667–16.723 | 18.653–19.395 |

The presentation interval includes display/driver pacing: lower CPU update cost
does not imply proportional frame-time or GPU-throughput improvement. The complete
check results, synthetic probe and platform limits are in Validation.md. Raw local
reports are retained under build/performance-local and are not shipped assets.

The complete native/sanitizer matrix for
[7be770e](https://github.com/NeightUp/Aster/actions/runs/49049343273) passed all
14 jobs, including Linux strict-Khronos and macOS scene-benchmark checks. Those
checks validate the reporting/graphics behavior; the speed comparison above
comes from the named Windows hardware only.
