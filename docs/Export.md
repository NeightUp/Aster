# Game export

The editor's **Export game** opens a saved-project preflight and packaging dialog. Its recipe
path defaults to the project manifest's name with the `.asterexport` extension;
relative paths start at the project root. **Validate package** lists the selected
files, scene documents and total content bytes, or reports validation errors.
Save scene edits and stop play before previewing. Changing the recipe input,
project or document revision clears the cached result. External file changes
require another validation. Preflight writes no archive. To package, enter a new
`.zip` output path in an existing folder and click **Export ZIP**. Recipe and
output paths are relative to the open project directory unless absolute.
The editor stays responsive and displays job progress, completion or failure;
**Cancel export** requests cancellation. Closing the editor also cancels/joins
the worker. The dialog can be closed and reopened while the job continues.

The worker installs the already-built runtime into an exclusively reserved
directory beside the destination, runs the existing validating Python packager,
then publishes the verified ZIP without replacing an existing destination. All
SDK/staging files remain inside that owned directory and are removed on normal
completion, failure and cancellation; cleanup errors are reported. Abrupt process
termination/power loss can leave the hidden work directory. Authoring writes and
play controls are disabled during export. External source changes are still
subject to the packager's per-copy/staged validation, not a filesystem lock.
Installer children clear DESTDIR/CMAKE_INSTALL_MODE so inherited development
settings cannot redirect or symlink the staged SDK. Preflight validation runs
synchronously through the editor's shared document model; packaging runs in
the worker and each tool has a three-minute deadline.

GUI export is a development-build feature: its generated ExportTools.json records
the configured Python interpreter, CMake, source packager and build directory.
Building AsterEditor also builds its matching runtime and scene tool. Reconfigure
after relocating development tools or the workspace. Missing export configuration
disables packaging while leaving scene editing available. Runtime SDKs and game
archives contain neither this configuration nor the interpreter/editor.

Live agents use `export.plan` with a recipe object and `export.start/status/cancel`
for the same background job. The CLI tools below remain independently available.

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

MinGW builds default to statically linking compiler runtimes into AsterRuntime
and AsterSceneTool, avoiding libc++.dll/libunwind.dll deployment. The MinGW
editor also selects static compiler runtimes by default for direct launching;
it remains excluded from runtime SDKs and games.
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
The MSVC import/export checks passed CI for b684fb8; local Windows checks use MinGW.

The installed executable still requires a compatible OS, graphics driver and
Vulkan loader. It does not install system software. Linux shared-library
deployment and macOS signing/notarization are not handled automatically.
Installation output alone does not
establish portability to a clean machine.

## Ubuntu deployment check

CI builds a runtime-only Ubuntu 24.04 container from the official image pinned
in Tests/Deployment/Ubuntu24.Dockerfile. It installs OS runtime libraries, Mesa
software Vulkan, Khronos validation and Xvfb; no compiler, CMake or Python is
added to the image. OS packages use the Ubuntu 24 repositories and their updates.
This is a test environment, not an image or dependency set shipped in a game.

The exported validation game is mounted read-only and runs as an unprivileged
UID, with network disabled and only temporary storage writable. It starts from
/tmp without --scene, exercises eight ticks/frames and requires Vulkan validation.
This checks runtime dependency closure without borrowing build-runner libraries.
It uses software Vulkan and offline audio; it does not replace hardware checks.
The image built successfully, but startup stalled in xvfb-run before the game
entered main. The wrapper had become PID 1; Xvfb's readiness protocol does not
notify that parent. The runner now uses Docker --init and the fixture rejects
PID 1 with a clear error. This addresses the documented
[Xvfb container readiness issue](https://unix.stackexchange.com/questions/244470/xvfb-not-sending-sigusr1-breaking-xvfb-run);
the clean-container check and complete Linux graphics job passed CI for ecf6854.
The exported game completed in seven seconds. Timeout diagnostics retain partial
output and clean up the uniquely named owned container. Docker is unavailable on the current
Windows workspace, so no local Docker installation was attempted.

On a Linux development host with Docker already available:

```sh
docker build -t aster-runtime-check:local -f Tests/Deployment/Ubuntu24.Dockerfile Tests/Deployment
python3 Tests/ExportGameSmoke.py "$(command -v cmake)" build/release build/release/AsterSceneTool Examples/EngineValidation.asterproject Examples/EngineValidation.asterexport build/clean-export-smoke-output --config Release --require-validation --container-image aster-runtime-check:local
```

## Windows file paths

The shipped editor, runtime, scene tool and core validation executable embed a
longPathAware application manifest. Wide file I/O can exceed MAX_PATH when the
machine's existing LongPathsEnabled policy permits it; Aster does not change
that policy. See Microsoft's [application and policy requirements](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation).
Static-library consumers must provide their own application manifest. Directory
component limits and the separate restrictions of shell/launcher APIs still apply.

The Windows graphics adapter currently requires its executable pathname to be
shorter than 260 UTF-16 code units. A test from an overlong binary location failed
natively during Vulkan startup on the local GTX 1660 SUPER stack; the exact
external failure is not isolated. Aster now rejects that location before loading
Vulkan, with a diagnostic to use a shorter executable directory. Project/asset
paths have no such adapter restriction and can remain deeply nested. This is a
documented graphics deployment constraint, not a claim that every Windows
Vulkan provider has the same fault.

The Windows manifest/deep-file test audits embedded resources without executing
application code, then creates and exports a deeply nested project. If OS policy
is disabled/unavailable it explicitly skips the behavioral part. The optional
GPU suite additionally packages a deeply nested start scene and runs it from a
short executable location; that explicit check requires the OS policy enabled.

## macOS Vulkan runtime

Graphics builds on macOS default to ASTER_BUNDLE_MOLTENVK=ON. Configuration
fetches the official public-API MoltenVK 1.4.2 archive into .tools, verifies its
immutable SHA-256 and copies only the bounded regular dylib/license members.
Runtime/editor/test build directories receive the adjacent universal dylib.
The runtime install component includes it and SDK metadata records its hash.
Exports copy and verify only explicitly recorded native libraries; missing,
changed, colliding or root-escaping dependencies fail before publication.
The same hashes are checked again by archive verification.

The default macOS deployment target is 12.0; an explicitly older target is
rejected when bundling. ASTER_BUNDLE_MOLTENVK=OFF retains system-loader development
behavior; macOS ZIP export requires the bundled library. Vulkan-Hpp/NVRHI and GLFW share the selected library provider (adjacent in a
flat SDK, Frameworks in an application), so
packaged startup does not depend on a system SDK or working directory.
Retained dependency revisions/licenses are listed in third_party/README.md.

`AsterRuntime --loader-test` queries the provider's API version without creating
a window, Vulkan instance/device or audio service. It must be used alone. macOS
CI checks this on the build and exported archive through --loader-only smoke
mode. These checks do not establish renderer correctness or Metal GPU support.
The macOS loader/export checks passed CI for 87541a6. Renderer readback, SSAO,
editor smoke, gizmos, input, live controls and exported-game presentation passed
the graphics job for 764e2b4 on Apple's Paravirtual device through MoltenVK.
This is hosted virtual-GPU evidence, not a physical-device compatibility survey.
Signing remains unverified. These macOS checks use NVRHI validation; Linux additionally requests
Khronos validation. Local Windows GPU tests use the installed Vulkan driver.

## CI validation archives

macOS and Linux graphics jobs upload the checked validation-game ZIP for seven
days. The configured matrix covers Debug and Release; filenames identify the
platform, architecture, selected configuration and source commit. The expanded
Release graphics matrix passed all 14 jobs for 376a52e after two job retries. These are internal test builds, not signed production releases.
The macOS archive is retained after loader verification so manual graphics
validation remains possible if the hosted runner cannot provide a suitable GPU.
Linux uploads follow the clean-container smoke. Uploads use MIT-licensed
actions/upload-artifact v7.0.2 pinned to immutable commit
cf430e030ddbb5b0abf93d22962f4752f3646cd9. No archive is committed to Git.
The macOS archive was retained successfully for 764e2b4 and the Linux archive for
ecf6854 after its clean-container check passed. Run a downloaded game with
--silent-audio for graphical validation without default-device playback.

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

Windows/Linux archives and legacy macOS SDK exports use the flat version-1
package: AsterRuntime(.exe), Content, retained notices, AsterRuntimeInfo.json,
AsterGame.json and AsterManifest.json. New macOS SDKs advertise appBundleVersion 1
and export version-2 application archives:

```text
AsterManifest.json
AsterGame.app/Contents/
  Info.plist
  MacOS/AsterRuntime
  Frameworks/libMoltenVK.dylib
  Resources/
    AsterGame.json
    AsterRuntimeInfo.json
    Content/...
    notices/...
```

The outer manifest remains next to the application and records the full relative
runtime path. The unsigned Info.plist follows Apple's [application bundle layout](https://developer.apple.com/library/archive/documentation/CoreFoundation/Conceptual/CFBundles/BundleTypes/BundleTypes.html).
It carries the executable, Unicode display name, application type, high-resolution
flag, identifier/version and the SDK's configured minimum macOS version when
present. The default identifier is org.example.aster.game- followed by a stable
24-character project-name hash, with version 1.0.0. For a release, supply your own
identity/version through create --bundle-id com.example.MyGame --bundle-version
1.2.3. Identifiers require dot-separated ASCII letters/digits/hyphens with an
initial letter; versions use three numeric components (1-9999, 0-99, 0-99).
Bundle options are rejected for SDKs without this capability. The macOS editor
export dialog offers optional Bundle identifier and Bundle version fields;
blank uses defaults. These session inputs reset when the project changes and do
not modify project/recipe files. Live export.start accepts bundleIdentifier and
bundleVersion strings independently. Syntax is checked on the editor thread
before a job starts; copied options reach the packaging worker without borrowing
scene/UI data. Unsupported SDK capability is reported by the packager. These
options do not sign or notarize the game.

The manifest records file byte counts, SHA-256 hashes and executable permissions. Publication is atomic
without replacing an existing destination: Windows rename or same-filesystem
POSIX hard-link publication. Filesystems without the needed operation report an
error. Reserved staging is cleaned on success/failure. Archive entries are regular
files. Verification rejects symlink entries, unsafe paths, Unicode-normalized case
collisions, file/directory ancestor conflicts and unlisted entries.
Permission checks include rejection of set-user-ID, set-group-ID and sticky bits.
Archive limits are 16384 entries, 1 GiB uncompressed data and a 4 MiB manifest;
the asset plan's stricter limits still apply.

Verify checks archive paths, recorded sizes/hashes/permissions and SDK/binary
consistency. Both package versions require bounded UTF-8 version-1 game metadata,
its exact fields and types, a valid name and portable start-scene path, and an
exact matching start-scene entry beneath Content. These envelope/path checks do
not decode scenes or assets; create retains shared engine validation of the
source and staged project. Version-2 verification also requires canonical XML plist data
bounded to 64 KiB, checks its fields against game/SDK metadata, and rejects files
outside the application roles. This intentionally excludes plist modifications and signing-specific files;
a future signing workflow must define its own final-package verification.
Hashes establish internal integrity, not publisher authenticity. Game behavior,
signing and native dependency installation require separate validation. Python and the editor are development tools and are not
included in or required by the exported game.
Successful create/verify calls emit a version-1 aster.export.result JSON object
on stdout; operation errors emit the same envelope with ok=false and an error
code/message on stderr, then exit 1. Command-line usage errors use argparse's
normal exit status 2.

## Packaged startup

The runtime also recognizes a physical executable beneath
`Application.app/Contents/MacOS`. That layout requires Info.plist and confined
sibling Resources/Frameworks directories: Resources holds AsterGame.json/Content,
and the macOS provider requires libMoltenVK.dylib inside Frameworks. Missing or
escaping bundle directories/libraries are rejected. The layout adapter checks
paths/file types, without parsing/signing the plist. The macOS loader/game checks
invoke the executable from the actual exported
application under a Unicode extraction path and an unrelated working directory.
Portable flat-host checks also assemble a development application-layout fixture.
On macOS the configured fixture additionally uses LaunchServices open with a new
instance, waits and checks separate bounded completion logs. Direct launch retains
its exit-code check because open does not propagate the application's exit status.
The macOS Debug graphics job for 4712e3a passed this route for the loader and both
example games, plus live custom-metadata export. These runner-created files
have no download quarantine; Gatekeeper and publisher signing remain unverified.

Extract the archive and launch AsterRuntime(.exe), or the macOS application
executable at AsterGame.app/Contents/MacOS/AsterRuntime for command-line checks.
AsterGame.json uses exactly
format `aster.game`, integer version 1, a nonempty name of at most 256 UTF-8
bytes without control characters, and startScene. Metadata is bounded to 64 KiB.
The executable locates itself through native Windows/Linux/macOS APIs, reads
metadata from its selected package root and resolves the start scene inside
that root's Content directory. Asset
paths remain relative to Content even when the scene is nested in a subfolder.
Startup is independent of the process working directory. Package markers with
missing/invalid startup metadata cause an error.

The normal game launch needs no arguments. QA can add --smoke --silent-audio to
exercise eight frames/ticks without opening an audio device. Explicit --scene or
--model keeps the development preview behavior and overrides packaged startup.
The runtime has no editor or live agent transport. Signing/notarization,
complete clean-machine checks
on all target systems remain pending. The hosted macOS GPU results are recorded
above; physical-device coverage remains limited.


## Escaped asset validation fixture

Tests/EscapedAssetSmoke.py creates a private project through AsterSceneTool,
authors its scene through validated document commands, and exports it using the
normal shared engine plan and staged checks. Its glTF source contains escaped
property/extension keys, names, BMP/astral resource filenames and escaped slashes.
The full mode reuses standalone startup, Unicode extraction, unrelated-CWD and
macOS LaunchServices checks; a Lua script asserts its Unicode mesh reference.
Original source bytes must remain unchanged.

Runtime.ExportedEscapedAssets is an explicit GPU CTest. Hosted Linux/macOS
Debug/Release workflows invoke the same fixture with their graphics checks.
Windows hosted CI uses --package-only, which builds/verifies the archive and
returns before runtime extraction/launch, without requiring a Vulkan provider.
--loader-only is a separate provider check and does not execute gameplay. Both
modes reject --require-validation instead of implying a GPU check. Native results
are recorded in Validation.md after observation.

## macOS signing compatibility check

ExportGameSmoke.py --adhoc-sign is an explicit macOS-only validation mode.
It copies the extracted application to a private Unicode-named test bundle,
signs each nested native library and then the application with an ad-hoc identity,
and verifies the bundle with codesign --verify --deep --strict. A deliberate
metadata-resource change must fail verification; the original bytes are restored
and verification must pass again before direct and LaunchServices startup.
Both loader-only and full game modes are configured in macOS Debug/Release CI.
Portable orchestration tests check ownership and rollback, without establishing
native signature validity. Actual hosted results are recorded separately.

This follows Apple's [inside-out signing and deep verification guidance](https://developer.apple.com/library/archive/technotes/tn2206/).
The SDK-bound export ZIP remains unchanged and is verified again afterward.
The signed test copy is not the original version-2 archive: signing changes
binary hashes and adds resource-seal files. The version-3 path below supports
publication of those changes; compatibility mode alone does not exercise it.
Publisher identity, hardened-runtime execution, notarization and quarantine
remain separate validations. This compatibility check uses no certificate,
account, network submission or machine security changes.

## Signed macOS archives

The exporter accepts --macos-sign-identity on macOS with an application-capable
SDK. Existing GUI/agent exports and CLI calls without this option retain unsigned
version-1/2 behavior. Signing uses an existing identity; the tool does not create
keychain items or download certificates.

Use --macos-sign-identity - for offline ad-hoc QA. With a Developer ID Application
identity name or certificate hash, the exporter requests Apple's secure timestamp
and hardened runtime for the application. Nested libraries are signed first with
the same identity. Native verification requires the Apple Developer ID chain and
the matching Team ID for the app and every library, following Apple's
[code-signing requirements](https://developer.apple.com/documentation/technotes/tn3127-inside-code-signing-requirements/)
and [nested-code signature model](https://developer.apple.com/documentation/technotes/tn3126-inside-code-signing-hashes/).

The new version-3 archive records final signed file sizes/hashes, including
Contents/_CodeSignature/CodeResources. Its signing record contains kind,
teamIdentifier, hardenedRuntime and sourceBinaries. The last field binds the
original runtime/library hashes to the unchanged AsterRuntimeInfo.json resource;
the SDK and source project remain untouched. Validation-only project files are
removed before sealing. The outer integrity manifest remains outside the app.
Failure during signing, native verification or final hashing prevents publication
and cleans the private staging directory. Existing file/payload bounds apply.

Portable verify checks archive integrity, layout and source provenance. To check
the actual code signature on macOS, use:

```sh
python3 tools/ExportGame.py verify Game.zip --native-signature
python3 tools/ExportGame.py verify Game.zip --native-signature --team-id ABCDEFGHIJ
```

The optional Team ID pins the expected Developer ID publisher and rejects ad-hoc
signatures. Native verification copies at most 2 GiB of compressed input to a
private directory, validates it before extraction, checks its code signature
without running the game, and removes the copy/extraction on success or failure.
Portable integrity checks alone do not authenticate a publisher.
Signed archives currently require a single-architecture Mach-O executable;
universal signed applications are rejected until every slice has policy checks.
Unsigned universal SDK exports retain their existing behavior.

ExportGameSmoke.py --signed-package creates an ad-hoc version-3 ZIP, checks native
verification after extraction, tests resource-tamper rejection/restoration and
launches the extracted app directly and through LaunchServices. This is configured
for macOS Debug/Release CI; actual outcomes are recorded in Validation.md.
Successful native checks retain the actual signed QA ZIP as an
Aster-Signed-Validation-macOS artifact for seven days, alongside the unsigned
validation archive. Artifact creation alone does not establish notarization.
Ad-hoc QA does not establish Developer ID/hardened-runtime execution, notarization
or downloaded-package Gatekeeper acceptance. Those require a real publisher setup
and separate native validation. No notarization upload is performed by this tool.

## Deferred publisher validation

On 2026-12-11 the user deferred actual macOS Developer ID, notarization and
downloaded-package validation because no Mac is currently available. They may
arrange a later session with a friend who owns one. Development and native/ad-hoc
CI checks continue; they do not establish publisher delivery acceptance.

For that later session, prepare a fresh tested build matching the Mac's CPU
architecture and supported macOS version, since CI artifacts expire after seven
days. Record loader/game startup, graphics and audio results with the build ID.
Publisher signing/notarization additionally needs a configured Developer ID
identity and authorized notarization setup; access to a Mac alone is insufficient.
No friend contact, credential setup or signing submission is requested now.

## Retained Windows QA archives

The Windows graphics CI jobs retain their verified EngineValidation game ZIPs as
Aster-Validation-Windows-X64-<configuration>-<commit>.zip for seven days, matching
the Linux/macOS archive retention policy. Each ZIP is the package already checked
by the matching MSVC build and dependency audit. Retention does not add a hosted
Windows GPU run: those jobs have no Vulkan device. Actual downloaded-package
hardware results are recorded separately in Validation.md. These are unsigned QA
artifacts, not publisher-authenticated releases.
