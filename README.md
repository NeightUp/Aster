# Aster

Aster is a C++20 3D game engine project targeting Windows, macOS, and Ubuntu 24+.
The current implementation provides a tested scene/entity core, persistent
projects, an agent-controllable standalone editor, and a GLFW/NVRHI Vulkan
renderer with glTF material maps, HDR tone mapping and diffuse/specular environment
lighting and an HDR sky, filtered shadow maps, SSAO, Jolt physics, Lua gameplay,
miniaudio and runtime-only game export. See `docs/Architecture.md` and
`docs/Validation.md` for delivered features, platform evidence and remaining limits.
The [production acceptance assessment](docs/ProductionAcceptance.md) summarizes
verified gates, deferred publisher checks and the remaining deployment limits.

## Build and test

With CMake 3.25+, Ninja, a C++20 compiler, and Python 3.9+ on PATH:

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Repeat with `release`. GCC/Clang on Linux/macOS can also use `sanitized` for
AddressSanitizer and UndefinedBehaviorSanitizer. On 64-bit Linux with GCC/Clang,
`thread-sanitized` provides a separate configure/build/test preset for the
concurrent agent transport and export-job checks. It instruments Aster and its
linked source dependencies and cannot be combined with `sanitized`. Follow the
[ThreadSanitizer toolchain requirements](https://clang.llvm.org/docs/ThreadSanitizer.html);
this preset is development-only and has no graphics/device test coverage.
A standalone deliberate-race probe must produce a real TSan diagnostic, so a
misconfigured or unsupported sanitizer runtime cannot count as a passing check.
Visual Studio users can instead configure with `cmake -S . -B build/vs`, then
build and test with `--config Debug` and `-C Debug` respectively.

On Windows without build tools, run these PowerShell commands from the repository:

```powershell
./tools/Bootstrap.ps1
./tools/Build.ps1
./tools/Build.ps1 -Preset release
```

Bootstrap downloads pinned LLVM-MinGW, CMake, and Ninja releases from their official
GitHub repositories and checks SHA-256 digests before extracting into `.tools/`.
It does not install system tools or change the persistent PATH. A checksum failure
stops the script; remove only the reported archive before retrying. Build.ps1
restores its temporary PATH after use. Build directories are specific to their
compiler: use a fresh directory when switching toolchains.

Dependencies are fetched at their pinned Git commits on first configure. Graphics
builds require the platform development libraries used by GLFW; on Ubuntu install
the X11/Wayland development packages and `libgtk-3-dev` listed in
`.github/workflows/ci.yml` (GTK is used only by editor project dialogs). A
Vulkan-capable driver is needed to run graphics. macOS builds fetch and bundle
the pinned MoltenVK provider automatically; see [game export](docs/Export.md).
For a CPU-only build use `-DASTER_BUILD_GRAPHICS=OFF`, or `Build.ps1 -Headless`.

Run `build/debug/AsterSceneCheck` (`.exe` on Windows) to exercise the scene core.
The [integrated validation game](docs/EngineValidation.md) exercises every current
component and the gameplay API with real assets, physics, audio and export.
`AsterEditor` opens the initial standalone scene editor. Entity edits commit on
Enter and share validated transactions and undo/redo with the agent tool. Run
`./build/debug/AsterEditor.exe --smoke` for its UI pixel, history and resize checks.
Open a renderable project with `--project Examples/Graphics.asterproject`; see
`docs/Projects.md` for the manifest, save behavior and viewport controls. Select an
entity in the hierarchy or viewport to use its translation, rotation or scale gizmo; each drag is one
undo step.
Choose New project to create a starter scene, manifest and export recipe in a
new directory, or use `AsterSceneTool create-project path/to/NewGame "My Game"`.
Choose Export game to preview the saved project's recipe and create a verified
ZIP in the background. Job status/cancellation are shared with live agents.

Export the input demo with `./tools/Export.ps1 -Project Examples/Input.asterproject -Recipe Examples/Input.asterexport -Output build/exports/Input.zip`.
The archive contains its runtime, explicitly listed content and checked hash
manifest. Extract it and launch AsterRuntime.exe. New macOS SDKs export an
AsterGame.app bundle with configurable identity/version metadata. See [game export](docs/Export.md)
for cross-platform commands, system dependencies and deployment limits.
Open `--project Examples/MaterialGallery.asterproject` to compare six metal and
dielectric spheres at three roughness values under a bundled Poly Haven HDRI.
See `Examples/Assets/README.md` for provenance and regeneration instructions.
For live agent control, see `docs/LiveAgent.md` and `tools/EditorAgent.py`. The
authenticated loopback endpoint is opt-in and uses the GUI's validated document
operations and undo history.

The compact editor toolbar provides isolated Play/Pause/Step controls. Simulation uses
a separate scene and offline audio; Stop restores the authoring view without
changing its history. See [play mode](docs/PlayMode.md) for agent controls and limits.

`AsterRuntime` opens a Vulkan 1.3 window with an optional textured material preview:

```powershell
./build/debug/AsterRuntime.exe --gpu-test
./build/debug/AsterRuntime.exe --smoke
./build/debug/AsterRuntime.exe --smoke --model Tests/Fixtures/Triangle.glb
./build/debug/AsterRuntime.exe --smoke --scene Examples/MaterialGallery.aster.json
./build/debug/AsterRuntime.exe --scene Examples/Physics.aster.json
./build/debug/AsterRuntime.exe --scene Examples/ScriptedPhysics.aster.json
./build/debug/AsterRuntime.exe --scene Examples/PrefabPhysics.aster.json
./build/debug/AsterRuntime.exe --smoke --silent-audio --scene Examples/Audio.aster.json
./build/debug/AsterRuntime.exe --scene Examples/Input.aster.json
```

The first verifies GPU clear, indexed triangle coverage/depth, and context recreation
without a window. The windowed checks present eight frames and resize before closing.
Use `--model <file>` without `--smoke` to keep the asset preview open.
`--scene <file>` loads a scene with assets confined beneath that scene's directory,
using the editor's shared HDR mesh/sky renderer. It uses the first authored camera
in entity creation order, or fits a default inspection camera when none exists.
Scenes with rigid bodies simulate at 60 Hz; the falling-spheres example shares
the material gallery assets. Lua lifecycle callbacks drive the scripted bouncing
spheres; see `docs/Physics.md` and `docs/Scripting.md` for API coverage and limits.
Exported games find adjacent content and start without scene arguments. Add `--require-validation` to
require Khronos validation layers. NVRHI validation is always on. LLVM-MinGW
runtime, editor and scene tool link compiler runtimes statically by default;
other development tests may need `.tools/llvm-mingw-20261202-ucrt-x86_64/bin`
on the current process PATH. `Build.ps1 -GpuTests` registers GPU readback,
gizmo gestures and a live editor integration check in CTest; it requires a working
desktop session. Agent transport tests also require loopback networking. GPU tests
are otherwise excluded from CPU suites.
GLSL shaders compile to embedded SPIR-V using the pinned, source-built glslang
tool; Python is needed for its build-time generated headers. CPU-only builds do
not require the shader tool. Python 3.9+ is required for export-integrity tests
even in a headless build. No compiled shader binaries are committed.

## Scene example

```cpp
#include "Aster/Scene/Scene.h"

Aster::Scene scene;
auto entity = scene.CreateEntity("Player");
auto& tag = scene.GetComponent<Aster::TagComponent>(entity);
tag.Tag = "Hero";
scene.DestroyEntity(entity);
// entity is now stale; IsAlive(entity) returns false.
```

Use the `Aster::Aster` CMake target to link the static engine library. See
`docs/SceneFormat.md` and `Examples/Validation.aster.json` for persistent scenes.
`SceneSerializer` saves all supported components with stable UUIDs and loads into
a separate owned scene, so a failed import does not damage the active scene. See
`docs/Architecture.md` for API contracts and the implementation roadmap,
`AGENTS.md` for development rules, and `GameEngineDoc.md` for the original brief.

`AsterSceneTool inspect Examples/Validation.aster.json` inspects scenes without a
GUI. It also validates files and applies versioned atomic command batches using
the editor's shared undo/redo model. See `docs/AgentCommands.md`.
