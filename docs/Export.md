# Game export

The `AsterRuntime` CMake install component creates a runtime-only installation:

```sh
cmake --install build/release --config Release --prefix build/runtime-sdk --component AsterRuntime
```

It contains `bin/AsterRuntime` (with .exe on Windows), AsterRuntimeInfo.json and
retained dependency notices. The SDK metadata records build/platform/compiler
information, supported game format and the installed binary's SHA-256.
Editor executables and libraries are excluded. Shader binaries are
embedded in the runtime. The current component retains the full third-party
notice collection, including notices explicitly marked as editor/tool-only;
those extra notices do not indicate linked editor dependencies.

MinGW builds default to statically linking compiler runtimes into AsterRuntime,
and AsterSceneTool, avoiding libc++.dll/libunwind.dll deployment.
ASTER_STATIC_MINGW_RUNTIME=OFF
restores dynamic compiler runtime linking for development; callers must then
provide the required DLLs. ZIP export requires static MinGW compiler runtimes.
The verified LLVM-MinGW distribution's runtime notices are retained verbatim.

MSVC builds default to ASTER_STATIC_MSVC_RUNTIME=ON. Aster and source-built
dependencies use matching static Debug/Release CRT settings, including Jolt and
GLFW. The selection uses CMake's
[runtime-library abstraction](https://cmake.org/cmake/help/latest/variable/CMAKE_MSVC_RUNTIME_LIBRARY.html).
Set the option OFF for dynamic-CRT development builds; distribute the appropriate
redistributables separately in that mode. ZIP export requires static MSVC runtime
metadata. Windows CI inspects runtime/tool imports for compiler-runtime DLLs and
creates/verifies the validation-game archive without requiring a GPU.
MSVC results for this change remain pending; local Windows checks use MinGW.

The installed executable still requires a compatible OS, graphics driver and
Vulkan loader. It does not install system software. Linux shared-library
deployment and macOS MoltenVK/signing/bundling are not
handled by this initial component. Their installation output alone does not
establish portability to a clean machine.

## Export asset plans

`AsterSceneTool export-plan <project.asterproject> <recipe.asterexport>` builds a
read-only plan through ProjectDocument and SceneDocument. A recipe has exactly
format `aster.export`, integer version 1, and assets/scenes arrays of portable
project-relative paths. The start scene is included automatically; scenes lists
additional scene/prefab documents, and assets lists every other file to package,
including dynamically used Lua/prefab resources and external glTF buffers/images.
See `Examples/Input.asterexport`.

The planner requires a saved project without an active gesture. It checks source
scene validation, decoded model/environment/audio assets, script-source bounds,
direct scene asset coverage, root confinement, ASCII case collisions and external
start-scene changes. It returns sorted files/scenes, project name, start scene and
total file bytes. Planning does not execute Lua or change history/files. Duplicate
identical paths coalesce. Limits are 1 MiB of recipe JSON, 8192 files, 64 scenes,
256 MiB per file and 512 MiB total data. JSON duplicate keys/unknown fields/types
are rejected. Unsaved authoring changes must be saved before planning.

Static planning cannot infer dependencies constructed in Lua. Transitive glTF
files must be listed explicitly; source model validation alone does not prove
their inclusion. The ZIP exporter validates a second plan using the copied data,
so omitted external glTF resources fail before an archive is published.

## Export ZIP archives

On the Windows workspace, after the initial build:

```powershell
./tools/Export.ps1 -Project Examples/Input.asterproject -Recipe Examples/Input.asterexport -Output build/exports/Input.zip
```

The wrapper incrementally builds Release runtime/tool targets, installs a matching
SDK and invokes the exporter with CMake's configured Python interpreter. Existing output files
are preserved; choose a new output name for another export. Use -Preset debug
for internal debugging, and Release builds for distribution.

With an independently configured toolchain and Python 3.9 or newer:

```sh
python tools/ExportGame.py create --scene-tool build/release/AsterSceneTool --runtime-install build/runtime-sdk --project Examples/Input.asterproject --recipe Examples/Input.asterexport --output build/Input.zip
python tools/ExportGame.py verify build/Input.zip
```

Create reads a saved project, copies only planned files into private staging,
decodes the staged assets through the engine and checks the packaged startup
metadata. Each copy checks file identity, size and modification timestamps while
streaming. The SDK's binary hash must match the runtime being copied. Filesystem
changes outside each copy interval are not a project-wide atomic snapshot.
Keep source files stable during export.

The archive contains AsterRuntime(.exe), Content, retained notices,
AsterRuntimeInfo.json, AsterGame.json and AsterManifest.json. The manifest records
file byte counts, SHA-256 hashes and executable permissions. Publication is atomic
without replacing an existing destination: Windows rename or same-filesystem
POSIX hard-link publication. Filesystems without the needed operation report an
error. Reserved staging is cleaned on success/failure. Archive entries are regular
files. Verification rejects symlink entries, unsafe paths, Unicode-normalized case
collisions and unlisted entries.
Permission checks include rejection of set-user-ID, set-group-ID and sticky bits.
Archive limits are 16384 entries, 1 GiB uncompressed data and a 4 MiB manifest;
the asset plan's stricter limits still apply.

Verify checks archive paths, recorded sizes/hashes/permissions and SDK/binary
consistency. Game behavior, signing and native dependency installation require
separate validation. Python and the editor are development tools and are not
included in or required by the exported game.
Successful create/verify calls emit a version-1 aster.export.result JSON object
on stdout; operation errors emit the same envelope with ok=false and an error
code/message on stderr, then exit 1. Command-line usage errors use argparse's
normal exit status 2.

## Packaged startup

Extract the archive and launch AsterRuntime(.exe). AsterGame.json uses exactly
format `aster.game`, integer version 1, a nonempty name of at most 256 UTF-8
bytes without control characters, and startScene. Metadata is bounded to 64 KiB.
The executable locates itself through native Windows/Linux/macOS APIs, reads
adjacent metadata and resolves the start scene inside adjacent Content. Asset
paths remain relative to Content even when the scene is nested in a subfolder.
Startup is independent of the process working directory. Package markers with
missing/invalid startup metadata cause an error.

The normal game launch needs no arguments. QA can add --smoke --silent-audio to
exercise eight frames/ticks without opening an audio device. Explicit --scene or
--model keeps the development preview behavior and overrides packaged startup.
The runtime has no editor or live agent transport. Signing/notarization,
macOS native dependency bundling, GUI export controls and clean-machine checks
on all target systems remain pending. macOS GPU execution is unverified.
