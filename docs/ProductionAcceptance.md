# Production acceptance assessment

Assessment date: 2026-12-14. Scope: [GameEngineDoc.md](../GameEngineDoc.md), with
the selected Aster name/repository and the user's deferred macOS publisher checks.

The available original-scope implementation, automated and local hardware
acceptance gates are reasonably satisfied within the tested configuration
envelope. All 14 jobs for [4451b91](https://github.com/NeightUp/Aster/actions/runs/49058018276)
completed successfully, including both native graphics configurations on Linux
and macOS with the strict real-process shutdown-output probes. Broader deployment
sign-off remains conditional on the external gates and residual issue below.

## Phase 2 editor acceptance

The requested [Phase 2](Phase2.md) increments are implemented: persistent gameplay
focus, text context menus, native project selection/recents/startup, compact
dockable/scalable chrome, attached-component authoring, viewport guides/tools and
branding/optional Windows console. Native checks include capture/keyboard
separation, project transitions, layout restoration, component history, guide
visibility, icons and readable 200% fields with deferred Enter/Undo. Detailed
per-increment tests and final CI status are in [Validation.md](Validation.md).

Local Debug/Release suites passed 116/116 each, including 26 GPU and five GUI
tests per preset. All fourteen CI jobs for source `239841b` passed in
[run 49388232224, attempt 2](https://github.com/NeightUp/Aster/actions/runs/49388232224),
including the retried macOS Release graphics job. Phase 2's implementation and
validation gates are reasonably satisfied within this tested envelope.
The current working artwork is the approved Aster Orbit design. The optional grid
is a foreground guide and guide toggles are session-local. Platform icon integration
outside Windows is additional work. The new partial-console exit correction is
scoped to its reproduced startup-error case; the historical editor failure below
remains undiagnosed. Mac publisher validation remains user-deferred.

## Original feature gates

| Area | Delivered path and observed evidence |
| --- | --- |
| C++/CMake and target systems | Static C++20 core and isolated platform/editor adapters; native Windows, Ubuntu 24 and macOS Debug/Release builds plus sanitizer checks are recorded in Validation.md. |
| Editor and AI authoring | Shared transactional model, UUID selection, validated commands/history, project/prefab/assets, gizmos and isolated play. Sixty normal editor edit/play/export/close sessions and four LLDB-attached sessions passed; current Release GUI controls/layout were reviewed on the GTX 1660 SUPER. |
| Requested rendering stack/features | GLFW/NVRHI/Vulkan, glTF PBR maps, HDR/tone mapping, HDRI IBL/sky, filtered shadows and SSAO. Pixel/readback tests cover these features; Windows hardware, Linux strict-Khronos Mesa and macOS MoltenVK results are separately identified. |
| Physics and gameplay | Pinned Jolt adapter, authored bodies/colliders, Lua lifecycle and component/entity/prefab/input/physics controls. The shared validation project covers all eleven serialized components and all 68 registered gameplay names. BlockFall exercises an actual authored and exported game. |
| Audio | miniaudio ownership/error/offline tests, authored sources and Lua controls; earlier Windows device hearing and pause/resume/stop checks have user confirmation. Current automated and visual checks were silent. |
| Standalone distribution | Runtime-only ZIPs, explicit content recipes, hashes/notices/dependency audits, native startup from unrelated directories and Unicode paths. Actual MSVC Debug/Release CI packages passed Windows GPU gameplay with System32-only PATH; clean Ubuntu runtime containers and native macOS direct/LaunchServices/ad-hoc signed checks have recorded passes. |

The full local suites passed 106 tests in both Debug and Release, including
25 explicit GPU and four GUI entries. After the final exact-message tightening,
the changed regression passed again in both configurations.
Editor.AgentOutputDiagnostics additionally proves that an injected graphics-cleanup
message after native EOF fails the harness despite exit code zero, while a benign
notice passes.

The Release editor visual pass exercised authored-camera preview, hard drop and
score display, Pause, one Step, Resume, Stop, asset browsing and maximize/restore.
Stop restored the 25-entity authoring scene, all panels remained visible, files
were unchanged and the editor exited cleanly. The exact downloaded MSVC Release
validation game also rendered through maximize/restore and exited cleanly after
2864 frames with no changed payload files or stderr diagnostics.

The original foundation assessment records source at 7be770e and harness work
through 4451b91. Phase 2 editor changes have separate validation above. Detailed
build IDs, artifact hashes, test outcomes and limitations are in
[Validation.md](Validation.md); timings and hardware are in
[Performance.md](Performance.md).

## External release gates and residual investigation

- Publisher-signed/notarized macOS delivery and downloaded-package Gatekeeper
  acceptance are user-deferred. They need a suitable Mac, real publisher setup
  and native validation. Hosted ad-hoc signing does not establish those results.
- A System32-only PATH on the development Windows machine is not a fresh Windows
  installation. Hosted Mesa/Apple Paravirtual checks and the local NVIDIA device
  do not establish every physical GPU/audio-device configuration. Broader
  clean-machine/physical-device deployment checks require those environments.
- The historical Windows editor c0000008 shutdown failure remains undiagnosed.
  It did not recur in the 60 normal and four current debugger-attached sessions;
  those passes do not identify its cause. Keep it open and retain a caller stack,
  exact build/project and redacted logs if it recurs. The workspace LLDB harness
  and stricter shutdown-output checks are available for that investigation.

Acceptance is conditional on this tested configuration envelope and the explicitly
deferred external gates. Do not describe an unsigned QA artifact as a trusted
publisher release, or the historical crash as fixed. The remaining field and
publisher checks are distinct from completing another engine feature milestone.
