# Distribution work

The `AsterRuntime` CMake install component creates a runtime-only installation:

```sh
cmake --install build/release --config Release --prefix build/runtime-sdk --component AsterRuntime
```

It contains `bin/AsterRuntime` (with .exe on Windows) and retained dependency
notices. Editor executables and libraries are excluded. Shader binaries are
embedded in the runtime. The current component retains the full third-party
notice collection, including notices explicitly marked as editor/tool-only;
those extra notices do not indicate linked editor dependencies.

MinGW builds default to statically linking compiler runtimes into AsterRuntime,
avoiding libc++.dll/libunwind.dll deployment. ASTER_STATIC_MINGW_RUNTIME=OFF
restores dynamic compiler runtime linking for development; callers must then
provide the required DLLs. This switch affects the game executable only.
The verified LLVM-MinGW distribution's runtime notices are retained verbatim.

The installed executable still requires a compatible OS, graphics driver and
Vulkan loader. It does not install system software. MSVC redistributables,
Linux shared-library deployment and macOS MoltenVK/signing/bundling are not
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
their inclusion. Files can also change after a plan is made. Staged-package
revalidation, copy-time stability/integrity checks, a no-arguments game entry point
and complete export workflows remain under development. This install component is
a distribution building block, not a completed game export. Current runtime
commands still supply `--scene` explicitly; assets resolve relative to that scene.
