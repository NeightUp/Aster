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

Game asset manifests, package validation, a no-arguments game entry point and
complete export workflows remain under development. This install component is
a distribution building block, not a completed game export. Current runtime
commands still supply `--scene` explicitly; assets resolve relative to that scene.
