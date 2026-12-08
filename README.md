# Aster

Aster is a C++20 3D game engine project targeting Windows, macOS, and Ubuntu 24+.
This first milestone provides a tested, headless scene/entity core and build
infrastructure. It is not yet an editor or a playable 3D runtime.

## Build and test

With CMake 3.25+, Ninja, and a C++20 compiler on PATH:

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Repeat with `release`. GCC/Clang on Linux/macOS can also use `sanitized` for
AddressSanitizer and UndefinedBehaviorSanitizer. Visual Studio users can instead
configure with `cmake -S . -B build/vs`, then build and test with `--config Debug`
and `-C Debug` respectively.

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

Run `build/debug/AsterSceneCheck` (`.exe` on Windows) to exercise the validation
scene. It verifies the currently delivered scene core; rendering and scripting
coverage will be added with those systems.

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
`docs/Architecture.md` for API contracts and the implementation roadmap,
`AGENTS.md` for development rules, and `GameEngineDoc.md` for the original brief.
