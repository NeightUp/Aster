# Validation record

## Approved Aster Orbit branding — 2026-12-14

The user-approved third concept replaces the draft: flat light-blue geometric A,
centered gold eight-point star, smooth orbit, upper-right pale-blue planet and
graphite rounded square. Slanted darker-blue lower bars remain behind the orbit.
The existing working polygon concept was refined in the single SVG source.
PNG/ICO, GLFW window pixels and ImGui toolbar/About geometry still derive from it.

The standard-library generator now accepts a bounded absolute M/L/C/Z closed
path subset, flattening cubics with a 1/64-source-unit tolerance. Shape/command,
token, coordinate, recursion, vertex and file limits remain explicit; unsupported
features and self-intersections reject before output publication. The wordmark
buffer uses the generated maximum contour length rather than the former 32-point
array. No dependency, renderer, runtime or console behavior changed.

Asset tests cover deterministic PNG/ICO/header bytes, all nine ICO sizes, cubic
approximation error, collinear reversals, work limits and malformed closed paths.
Malformed fixtures now use independent geometry rather than string replacements
that could stop modifying the artwork after a revision. C++ icon checks cover
gold/blue/darker-blue/planet coverage, antialiasing and wordmark ownership/drawing.
The first Debug run exposed overestimated new palette-area thresholds; corrected
thresholds passed the subsequent full 116/116 Debug suite (192.05 seconds).

The 16–256 pixel size sheet and 256-pixel preview were visually inspected. The
rebuilt Debug editor showed the new native window icon, toolbar mark and About
wordmark, with smooth orbit alignment and visible darker lower bars. Its private
BlockFall session exited zero with files unchanged and no graphics diagnostics.
Debug/Release generated PNG/ICO/header bytes match, as do their copied resources.
The full Release suite passed 116/116 (116.07 seconds). Both presets include
26 GPU/five GUI checks, including embedded Windows icon resources and console
regressions. Formatting, full diff review and git diff --check passed. Hosted
Linux/macOS and sanitizer results for this branding increment have not yet been
observed; the earlier fourteen-job pass below applies to the pre-revision source.

## Phase 2 acceptance gate — 2026-12-14

All 14 jobs for source commit `239841b` completed successfully in
[CI run 49388232224, attempt 2](https://github.com/NeightUp/Aster/actions/runs/49388232224):
Windows, Linux and macOS Debug/Release headless and graphics configurations,
plus address/undefined and thread sanitizers. Attempt 1 had thirteen successful
jobs and a cancelled macOS Release graphics job with no runner or executed
steps. Retrying that job succeeded; the overall run is now completed/success.
No source changes followed this tested commit in this acceptance update.

The requested Phase 2 implementation and validation gates are reasonably
satisfied within the tested envelope. Local Debug/Release suites passed 116/116
each, including 26 GPU/five GUI tests per preset, with the rebuilt Debug test
rechecked after the test-only shadow correction below. Native usability checks
and the user's physical gameplay-input confirmation are recorded per increment.
The replaceable logo remains a draft, guide toggles are session-local, and the
grid is a foreground overlay. Native non-Windows icon integration, physical
platform/device coverage and the historical unreproduced Windows editor exit
issue remain limitations. macOS publisher validation remains user-deferred;
this CI result does not establish signing, notarization or Gatekeeper acceptance.

## Phase 2 sanitizer compilation correction — 2026-12-14

The cedf429 CI sanitizer job rejected a test-local `rejected` variable that
shadowed an earlier local under GCC's `-Werror=shadow`. Renaming the inner flag
to `invalidArgument` preserves the rejection checks and changes no product code.
The full Debug suite passed 116/116 before this rename; its rebuilt TextWidgets
test also passed afterward. The full Release suite passed 116/116 after the
rename (26 GPU/five GUI tests, 106.46 seconds). Formatting, full diff review and
git diff --check passed. Replacement CI passed all fourteen jobs as recorded
above. Usage documentation now reflects the viewport View menu and the
attached-component inspector.

## Phase 2 scaled forms and console lifetime — 2026-12-14

A native 200% pass exposed the Inspector's fixed label reserve squeezing fields
to near-zero width. Inspector-only responsive layout now places labels above controls
when needed and wraps vector cells without changing their IDs. Vector labels
identify XYZ/WXYZ order and entity actions wrap. The shared adapter preserves
next-item metadata, native undo/selection and Enter-only commit boundaries.
Invalid frames, null arguments and reserved callbacks reject before changing
ImGui scopes. Other text-widget callers retain their existing layout.

Headless text tests exercise narrow/full-width reflow, 2x font scale, retained text
and numeric undo, wrapped vector ownership/editing, rebuilt document-backed drafts
and deferred Enter commits. Rejection checks inspect ID/width/group stacks and
metadata. The scaled fixture explicitly loads its default font so ImGui does not
change its implicit font-selection heuristic during the test. Native 200% checks
showed readable name/transform/camera fields. A letter-key edit left the scene and
revision unchanged until Enter; scene Undo then restored the exact baseline.
Sky bulk text injection did not insert in the GLFW field, so native-style letter
keys were used. The private session exited zero with project files unchanged.

Expanded Windows console tests cover stderr-only error exits without graphics,
stdout-only native smoke, mixed pipe/file destinations and explicit NUL suppression.
The new stderr-only case exposed a reproducible startup-error exit fault. An owned
LLDB probe stopped in GetFileType beneath CRT exit/loader processing after early
console detachment. Retaining the process-owned console association through CRT
teardown resolved the reproducer; Windows releases it at process exit. Debug
argument/console regressions now return the expected exit codes. Temporary debugger
rendezvous code was removed. This new --console-path diagnosis does not identify
the historical normal-editor c0000008 failure, which remains open.

Full Debug/Release configure/build/CTest passed 116/116 each (26 GPU/five GUI per
preset), with six focused Debug checks after final redirection refinements.
Formatting, entire diff review and git diff --check passed. The final
cross-platform matrix remains pending.

## Phase 2 branding and Windows application launch — 2026-12-14

One bounded, original draft SVG now generates multi-size PNG-backed ICO entries,
a PNG preview, immutable RGBA window pixels and ImGui mark geometry. The toolbar
and About wordmark share that source. Windows embeds icon resource 101, sets the
window/taskbar mark and uses the GUI subsystem. Standard shortcuts can inherit
the executable icon; no Desktop installation occurs. Approved artwork remains
separate; replacement/format limits are documented in Branding.md.

--console attaches/allocates only when unredirected streams need a console and
retains existing stdout/stderr pipes/files. The detached Windows probe gives the
editor only a stdout pipe, requiring console allocation for missing streams, and
checks output after a successful native exit. Fully redirected and mixed pipe/file
argument-error checks preserve stderr and exit 1 without dialogs. With no output
destination, a native GUI error dialog shows the failure. Runtime/scene-tool entry
points, Unicode argument decoding and authenticated agent transport are unchanged.

Windows Debug/Release configure/build/CTest passed 116/116 each (26 GPU/five GUI).
Six focused Debug checks passed after the error-dialog refinement, including real
agent integration and rejection of graphics output appended after stderr EOF.
The final explicit-include/flag-scan refinements passed five focused checks in
each preset. Formatting, complete diff review, actionlint and git diff --check
passed.
Branding tests check immutable pixel ownership, anti-aliased RGBA, wordmark frame/
size validation, deterministic PNG/ICO structure/CRCs and rejected SVG inputs.
Windows tests inspect the actual PE GUI subsystem and embedded nine-image icon
group using data-only resource loading. Linux/macOS graphics CI additionally runs
the captured console smoke; native matrix results are pending.

Native Debug checks reviewed the title-bar, taskbar, toolbar and About marks in a
private BlockFall session. It exited zero without graphics diagnostics or project
file changes. A detached, uncaptured invalid launch displayed a readable startup
error dialog; acknowledging OK produced the expected exit 1. The draft logo is
not described as approved. Platform bundle/window icons outside Windows and Mac
publisher/signing/notarization validation remain outside this increment.

## Phase 2 MSVC test include correction — 2026-12-14

The 64df5c9 matrix completed with ten successful jobs: Linux/macOS headless and
graphics in both configurations, plus address/undefined and thread sanitizers.
All four MSVC jobs failed compiling ViewportToolsTests.cpp because std::to_string
was used without explicitly including string. The other toolchains supplied
that declaration transitively. The test now includes string and cmath directly;
the new branding test also explicitly includes string. All four MSVC jobs later
passed for b778bff, confirming the include correction. Superseded inspector/workspace runs were
cancelled and are not full passes.

The b778bff matrix finished with thirteen successful jobs and a cancelled macOS
Release graphics job. It is not recorded as a full matrix pass; the final source
revision will run the complete gate again.

## Phase 2 viewport tools and guides — 2026-12-14

The viewport has a compact wrapping Move/Rotate/Scale toolbar, W/E/R shortcuts
while focused and editing, F framing and a View menu with front/perspective
presets, scene-camera preview, reload and guide toggles. Display-only orientation
changes validate finite yaw/safe pitch and preserve focus/distance and scene data.
Optional ground grid, origin axes and orientation triad are clipped foreground
guides, hidden during playback/authored-camera preview. The grid is off by default,
fades near grazing angles and is not depth occluded. Toggles are session-local;
scene captures continue to omit GUI/gizmos/guides.

Full Windows Debug/Release configure/build/CTest passed 112/112 each, including
25 GPU/four GUI tests per preset. Five focused Debug tests passed after final
preset/fade refinements. New headless
tests cover focused W/E/R/F, text/popup/gesture/capture/playback suppression, real
View-menu preset selection, narrow wrapping, Vulkan-volume line clipping across
near/far/behind-camera boundaries, finite bounded endpoints, invalid inputs,
disabled/tiny guide rendering and clip-stack preservation on matrix rejection.
Real GPU gizmo tests additionally check orientation changes, rejected pitch/yaw,
unchanged focus/distance and front-view restoration. Formatting, entire diff
review and git diff --check passed.

Native Debug checks in private BlockFall copies confirmed W/E/R selection, scene
camera suppression and F returning to editor framing. A first grid check exposed
an edge-on overdraw band; after the fade correction, perspective overview showed
the ground plane and rotated triad while Front view hid the grazing grid. Playback
hid all guides, R still restarted captured gameplay, Escape released capture and
Shift+F5 restored 25 stopped authoring entities. Both sessions exited zero without
graphics diagnostic prefixes and project files were unchanged. Cross-platform CI
is pending; branding/optional console remain Phase 2 work.

## Phase 2 component inspector — 2026-12-13

The Inspector now shows attached components in collapsible sections and offers
missing types through Add Component. Requested components open cancellable drafts;
only Apply/Enter uses the existing validated document commands. Physics keeps its
body/collider transaction and transform dependency. Per-entity UUID widget scopes
separate collapse/text state. Field widths align, the entity actions are separated,
and an inactive dock tab does not submit its Inspector body.

Editor.InspectorSections uses real ImGui mouse events to open the menu, select the
first missing type, collapse sections and switch entity scopes. It checks draft
ownership across selection/replacement, clearing after attachment and invalid
requests/frame use. Existing document, physics and text tests retain validation,
history/dependency and text-editing coverage. Full Windows Debug configure/build/
CTest passed 111/111 in both Debug and Release, including 25 GPU and four GUI
entries each. Five focused Debug checks passed after refinements; the final
empty-selection hint passed a Debug rebuild/native smoke and full Release suite.
Formatting, entire diff review and git diff --check passed.

Native Debug checks in a private BlockFall copy showed only Tag/Transform/Camera
on the camera entity; attached types were absent from Add Component. A light was
added, undone and redone, with owner-thread read-only snapshots confirming the
component data. Physics added both body and collider, preserved the existing
transform and undid as one history entry, restoring the exact prior scene. A
blank Lua path was rejected without changing scene/revision; Cancel removed the
draft. Component collapse worked. The editor exited zero without graphics output
errors and private project files were unchanged. Native CI is pending; viewport
and branding work remains.

## Phase 2 compact workspace — 2026-12-13

EditorChrome provides File/Edit/View/Project/Help menus, owned action requests,
a compact playback toolbar and status bar. Scene operations remain in the owner
and shared document model. Hierarchy, Inspector and Viewport share the main dock;
Assets/Diagnostics and optional Project tools occupy the lower dock. View handles
closed-panel restoration/reset and 75–200% scale. Theme dimensions are rebuilt
outside frames. Version-2 layout data stores visibility/scale and migrates v1
docking data. Invalid appearance data preserves the source file. Runtime/core
and live transport ownership are unchanged.

Full Windows Debug/Release configure/build/CTest passed 110/110 each, with 25 GPU
and four GUI tests. Final refinements passed five focused layout/chrome/native
editor checks in both presets. Editor.Chrome exercises actual ImGui menu clicks,
disabled actions, Ctrl/Cmd mapping, play/pause/resume/stop shortcuts, text/gameplay
shortcut suppression, repeated scale changes, 800x600/1280x800 dock bounds and
Release-visible context/frame/scale validation. Layout tests cover v1 migration,
v2 visibility/scale round trips and malformed appearance data. A queued-modal
regression waits for newly exposed hosts to settle; native Ctrl+N and File > Export
then opened on their first request from a hidden Project pane.

Native Debug/Release checks reviewed the graphite workspace and corrected an
initial Assets footer that left too little list height. File rows and controls
are now visible at default height. Inspector closed/reopened through View. An
isolated Release editor saved 125% scale and a closed Inspector, then reloaded
both after restart. Reset restored Inspector without changing scale; its saved
JSON was checked. Toolbar Play and real D moved BlockFall x=4 to x=5 with capture
retained. F6 did not pause captured gameplay; after Escape, F6 paused, F5 resumed
and Shift+F5 restored the 25-entity authoring scene. All private sessions exited
cleanly with original project files unchanged. Automated splitter dragging did
not establish physical resize behavior; restored/resized/reset dock geometry is
covered headlessly, and earlier physical docking checks remain separate.

Formatting, full diff review and git diff --check passed. Native cross-platform
CI for this workspace increment is pending. The preceding Objective-C correction
has an observed macOS Debug graphics pass; the remaining matrix is still pending.
Inspector presentation, viewport tools/overlays and branding remain Phase 2 work.

## macOS dialog build correction — 2026-12-13

The c33953c matrix completed with 12 successful jobs and two macOS graphics
configuration failures. Both macOS headless presets and both sanitizer jobs
passed; Windows and Linux graphics passed. The failing generators reported
missing CMAKE_OBJC_COMPILE_OBJECT after Objective-C was first initialized under
the dependency function used for GLFW. Enabling Objective-C later did not restore
the root directory's compile rules. The root project now enables it before any
dependencies, only for Apple graphics builds. The immutable dialog source is
unchanged. Windows Debug/Release configure checks passed; native macOS confirmation
is pending in the correction's CI run. This is unrelated to deferred publisher
signing/notarization. Earlier 8bb96b3 and 2fb5b3a matrices were superseded/cancelled;
they are not recorded as full passes.

## Phase 2 native project management — 2026-12-13

The editor now offers native project-file and creation-parent pickers, manual
paths, a New/Open/Recents startup window and a twelve-entry recent list. An owned
pending path unifies GUI open requests and preserves the unsaved-change prompt;
queued transitions are rejected during playback, exports and active gestures.
The native adapter uses immutable NFDe 1.2.1 (zlib notice retained), RAII dialog
initialization/path ownership and UTF-8/native paths. Linux GTK initialization
does not change the engine numeric locale. Runtime/headless targets do not link
the dialog adapter or GTK; Linux graphics CI now installs libgtk-3-dev.

RecentProjects has headless behavior tests for ordering/bounds, lexical and
Windows Unicode case duplicates, Unicode round trips, missing entries, removal,
malformed/duplicate-key/version/type/relative-path/oversized data, publication
conflicts and staging cleanup. Invalid loads preserve memory and cannot save;
external preference edits are preserved. Smoke/no-layout sessions bypass disk
persistence. Debug and Release configure/build/CTest passed 109/109 tests each,
including 25 GPU and four GUI entries. Final UI refinements passed five focused
project/editor checks in both presets. Formatting, full diff review, actionlint
and git diff --check passed. The upstream license retains its original bytes.

Native Windows Debug checks opened the startup screen and real file dialog,
loaded private BlockFall content, reopened it from Recents, added an entity and
verified that Cancel on the recent-open unsaved prompt preserved all 26 entities.
Undo returned to 25 without writing project files. Directory-picker cancellation
preserved the draft. A subsequent real Release directory selection filled the
owned parent/My Game path and Create opened the expected one-camera starter
project; its manifest was inspected. Both sessions exited cleanly with their
original private example files unchanged. Owned-modal accessibility typing was
unreliable in automation, so the final directory check selected the known initial
directory using visible controls. Native Linux/macOS picker interaction and
Wayland parent-window behavior remain unverified; hosted compile/smoke results
will be recorded separately. Mac publisher checks remain deferred.

## Phase 2 text editing menus — 2026-12-13

TextWidgets supplies right-click Undo, Cut, Copy, Paste, Delete and Select All
for editor project/creation, inspector and export text/numeric fields. It retains
the pinned ImGui selection/undo engine and uses a callback replacement for one
paste undo record. It does not send synthetic global keyboard shortcuts.
Read-only/disabled/password restrictions, bounded filtered UTF-8 clipboard data,
capacity checks and an unavailable-Paste tooltip keep invalid edits out of fields.
Existing scene transaction and Enter/Set-button commit boundaries remain active.

Windows Debug and Release configure/build/CTest passed all 108 tests each,
including 25 GPU and four GUI entries. The headless Editor.TextWidgets check uses
actual ImGui mouse/menu/key events with an isolated memory clipboard. It covers
inactive-field activation, reverse Unicode selection, multibyte/non-BMP paste,
one-step menu undo and keyboard redo/undo, cut/delete/select-all, read-only copy,
disabled fields, malformed/oversized clipboard rejection, a valid replacement
character, unsigned/scalar/vector numeric conversion, rebuilt inspector buffers,
Enter-only return behavior and Release-visible public precondition failures.
Final adapter refinements passed five focused text/editor integration checks in
both Debug and Release. Formatting, full diff review and git diff --check passed.

A real Release editor displayed the six-command menu and dismissed it with
Escape. Native clipboard menu automation was inconclusive; deterministic editing
coverage above establishes the adapter behavior, while the existing GLFW system
clipboard backend is unchanged. The private project remained unchanged and the
editor exited cleanly. Cross-platform CI for this increment is pending; the
remaining Phase 2 work and deferred Mac publisher checks remain separate.

## Phase 2 persistent gameplay focus — 2026-12-13

The user reported that one physical arrow reached BlockFall, then ImGui keyboard
navigation took over until another viewport click. Gameplay routing previously
required hover/focus on every frame while ImGui navigation stayed globally active.
The editor-only GameplayFocus owner now latches capture on a running image click,
disables editor keyboard navigation before NewFrame and releases on Escape,
outside clicks, application focus loss, pause/stop/fault or a hidden viewport.
It consumes the activation click, preserves subsequent gameplay clicks and native
input edges, and releases held controls through the existing accumulator. Editor
camera navigation and picking do not compete with captured gameplay. A blue hint
shows ownership and release controls. Runtime and core input behavior are unchanged.

Windows Debug and Release configure/build/CTest passed 107/107 tests each on the
GTX 1660 SUPER. The new headless Editor.GameplayFocus regression checks lifecycle,
held/repeated/letter/arrow events, once-only releases, unchanged native input,
application refocus without silent capture, and missing-context validation. It
also pumps real ImGui key events through a horizontal button row: arrows, D,
Space and Enter cannot navigate/activate editor controls during capture; keyboard
navigation/activation works again after release.

A real Release BlockFall session used native Computer Use keyboard input and a
read-only agent observer (no simulated gameplay snapshots). Native letter D
changed live x=4 to x=5 while capture stayed active. Console-based observation
initially released focus by activating another process; moving observation to
the existing automation process avoided that artifact. The tool's Right Arrow
still did not move gameplay, matching its previously observed limitation. The
user then confirmed repeated physical Right/Left arrows and D/A continued to
control the game without editor navigation, and Escape changed the capture hint.
The interactive editor exited cleanly with private project files unchanged.

Full diff review, C++ formatting and git diff --check passed. Native CI for this
increment is pending. The original Phase 2 brief is preserved in Phase2.md; its
remaining clipboard, project-management, interface, inspector, viewport and
branding work is not described as implemented. Mac publisher checks stay deferred.

## Final available acceptance gates — 2026-12-13

All 14 jobs for [4451b91](https://github.com/NeightUp/Aster/actions/runs/49058018276)
completed successfully. The observed matrix includes native headless Debug/Release
builds on Windows/macOS/Ubuntu 24, both sanitizer jobs, Windows MSVC graphics builds,
static-runtime dependency audits and retained game ZIPs, Linux strict-Khronos
renderer/benchmark/editor/export and clean-runtime container checks, and macOS
MoltenVK graphics/direct/LaunchServices/ad-hoc signed exports in both configurations.
The exact-message AgentOutputDiagnostics regression passed natively in both
Linux and both macOS graphics jobs; its expected injected diagnostic did not mask
an additional real diagnostic. This completes the previously pending native checks
for the shutdown-output guard and its regression probe.

Intermediate b92061f, 9b5b2ce and 59bde89 matrices were superseded/cancelled by
subsequent reviewed validation changes. Their partial results are not described
as complete passes. The complete final 4451b91 matrix includes all those changes.
Local 106-test Debug/Release suites, final focused predicate checks, 60 normal
and four LLDB editor sessions, exact downloaded MSVC package runs and visual
reviews are detailed below. No engine/runtime/editor source changed in this
acceptance pass. See ProductionAcceptance.md for the original-scope assessment.

Available feature/automated/local-hardware acceptance gates are reasonably
satisfied for the recorded configurations. Broader production deployment remains
conditional: actual Mac publisher/notarization/download acceptance is user-deferred,
additional clean-machine/physical-device environments are unavailable here, and
the historical Windows editor c0000008 investigation remains open without a
reproduction or caller stack. Successful soak checks are not a diagnosis or fix.
No certificate, system-security setting or saved editor layout was changed.

## Late-output regression and visual acceptance pass — 2026-12-12

Editor.AgentOutputDiagnostics now exercises the real live-editor scenario twice,
appending a controlled stderr line only after the editor stream reaches EOF.
Both native processes must exit zero: the graphics-cleanup diagnostic must be
rejected by AgentEditorSmoke, while a benign native notice must be accepted.
Only the editor process is intercepted; the separate PNG-client subprocess keeps
its normal pipes. The expected failure is matched exactly so an unrelated graphics
diagnostic cannot hide alongside the injected message. The first temporary probe
also intercepted that client and produced a Python reader error; restricting the
target corrected the probe before this committed test was executed. Globals are restored and redacted logs retained
in a private per-run scratch directory, including unexpected failure paths.

Windows Debug and Release configure/build/CTest passed all 106 tests each,
including 25 GPU and four GUI checks. The new regression passed in both. After
tightening the expected failure to an exact message match, the focused regression
passed again in Debug and Release (26.52 / 21.31 seconds). Python compilation,
actionlint, full diff review and git diff --check passed. Linux strict
Khronos and macOS native invocations subsequently passed the final 4451b91 matrix
recorded above.

Computer Use reviewed the Release editor with a private copy of BlockFall and
--no-layout. The authored camera displayed the board/controls; silent Play spawned
its active/ghost/next pieces; a real Space press locked a piece and updated score.
Pause held simulation, Step advanced ticks from 1526 to 1527, and Resume advanced
again. Stop restored the original 25 authored entities. Hierarchy, Inspector,
viewport and asset browser remained visible/usable; maximize/restore preserved
the layout and aspect. The editor exited zero with empty stderr and unchanged
private project file hashes. No saved layout or audio device was used.

The exact downloaded MSVC Release game was also visually reviewed from its
Unicode extraction directory, with unrelated CWD and System32-only PATH. The PBR
sphere, environment reflections and overlapping transparent cards rendered;
maximize/restore retained correct proportions. It exited zero after 2864 presented
frames and 2881 real-time fixed ticks, with offline audio peak 0.025, empty stderr
and unchanged extracted files. These are observations on the local GTX 1660 SUPER,
not broad hardware or clean-machine acceptance. No engine/runtime/editor source
has changed since 7be770e; this acceptance increment changes test infrastructure.

## Editor shutdown output and Windows package acceptance — 2026-12-12

The live-editor harness previously relied on the native exit code and the
editor's pre-destruction graphics error count. It now also requires complete
output-reader shutdown and rejects NVRHI/Vulkan/graphics-cleanup diagnostics,
including messages emitted during destruction after that count was checked.
A separate 16-line diagnostic tail cannot be evicted by ordinary output; the
general 1000-line tail and token redaction remain bounded. Native/debugger notices
without those prefixes are allowed. This is a test-quality correction, not a
claimed engine shutdown fix.

Four positive and four benign-message classification checks passed. Windows
Debug and Release configure/build/CTest each passed all 105 tests with the new
harness. Four further real-editor LLDB-attached sessions (two per configuration)
passed outside the sandbox, with the debugger retained through native exit.
Before this harness change, a bounded 60-session normal soak (30 Debug, 30
Release; 667.72 seconds total) passed every edit/history/play/project/export/close
scenario and native exit check. The historical c0000008 editor failure was not
reproduced in either batch and remains undiagnosed. Full diff review, Python
compilation and git diff --check passed. The stricter native matrix subsequently
passed all 14 jobs for 4451b91, as recorded above.

The actual retained b92061f Windows Debug/Release game ZIPs were downloaded from
CI (artifacts 16650592302 and 16650068474), verified before extraction and tested
on the GTX 1660 SUPER. Both identify MSVC 19.52.37029.0 with staticMSVCRuntime=true.
Each exact executable passed loader startup, eight-frame scripted gameplay with
offline audio, and a 32-sample benchmark from an unrelated working directory
under a PATH containing only System32. Unicode extraction paths were used. Both
benchmark reports recorded 48 simulation ticks and zero deferred frames. All
38 extracted file hashes/names and both archive verifications were unchanged
after execution; stderr was empty. Independent PE inspection found only SHELL32,
KERNEL32, USER32 and GDI32 imports. This tests real MSVC game execution on the
local driver; it is not a clean-Windows installation or SmartScreen trust test.

| Configuration | Downloaded ZIP SHA-256 |
| --- | --- |
| Debug | b5e934d2907767e87ee51ecaa92f85c3592e5213886f384b8e645d30f3040d9a |
| Release | 776119f0c5acd1d0970564b00748ca94dac4b5ececc490a1c15ce16359745cca |

Artifacts, extracted games, command logs and batch results remain under ignored
build/msvc-acceptance*, build/acceptance-soak and build/acceptance-debugger.

## Windows artifact retention for cross-toolchain acceptance — 2026-12-12

The Windows MSVC graphics jobs already create, audit and verify a real exported
EngineValidation ZIP but previously discarded it. CI now copies that verified
ZIP to a configuration/commit-specific name and retains it for seven days using
the existing pinned artifact action. No runtime, exporter or dependency changes
are included. Workflow review, actionlint and git diff --check passed. The current
engine code passed local Debug/Release 105-test suites and the complete 7be770e
native matrix; the new upload steps and downloaded-package hardware checks
subsequently passed as recorded above. The integrated-game guide now correctly
describes editor play's default offline output and existing explicit Audible play
option.

## Shared-model preparation — 2026-12-12

Repeated model-path resolution was identified in SceneAssets::Prepare: each
instance previously resolved its model path twice, even when all instances
shared the same immutable cached model. The private entry loader now resolves
once per distinct authored path in each Prepare call. The temporary lookup owns
its keys and borrows stable std::map entries only for that call. All instance
validation and fresh path checks on subsequent calls remain active.

Windows Debug and Release configure/build/CTest each passed 105/105 tests,
including 24 GPU tests. A final focused Debug rebuild/Assets.SceneOwnership check
also passed after direct-header and Unix-only test additions. The new behaviors
cover 64 shared instances/two assets, individual mesh-index rejection, independent
bounds/transforms, missing-path rejection despite a loaded model, and recovery.
Unix CI additionally checks a cached alias retargeted outside the root; that
branch is not exercised locally. Full diff review, C++ formatting and whitespace
checks passed.

All 14 jobs for [7be770e](https://github.com/NeightUp/Aster/actions/runs/49049343273)
subsequently completed successfully. This includes native MSVC Debug/Release
headless and graphics/packaging, Linux/macOS headless configurations, both
sanitizers, strict-Khronos Linux graphics/benchmark/export and clean runtime
containers, and macOS graphics/benchmark/ad-hoc signed exports in both
configurations. Unix shared-path/symlink tests passed natively. The full matrix
establishes the include correction and shared-model change together; it does not
diagnose the earlier intermittent editor failure or establish publisher-signed
macOS delivery. Publisher-signed macOS delivery validation remains user-deferred.

Twelve sequential Release runs alternated the preserved 541915d runtime and the
changed build, on an AMD Ryzen 5 3600 (6 cores / 12 logical processors) and
GTX 1660 SUPER at 1280x720 with NVRHI validation and no Khronos layers. Each
collected 240 samples after 16 warmup frames, simulated 256 ticks with offline
audio/empty input, reported zero deferred frames, and left its source unchanged. No stderr diagnostics occurred. Raw reports, probe
source and both local executables remain in ignored build directories.

| Scene / build (three runs) | Update mean range (ms) | Frame mean range (ms) | Frame P95 range (ms) |
| --- | --- | --- | --- |
| BlockFall before | 23.562–23.929 | 25.021–25.391 | 28.526–29.724 |
| BlockFall after | 1.128–1.157 | 16.621–16.651 | 16.945–18.238 |
| EngineValidation before | 3.213–4.072 | 16.633–16.675 | 16.892–19.282 |
| EngineValidation after | 2.266–2.345 | 16.667–16.723 | 18.653–19.395 |

The BlockFall improvement is in CPU update work; the changed build spends most
of its frame interval in presentation/pacing. EngineValidation's total frame
time remains paced despite lower update cost. These results do not measure GPU
execution time or establish performance on another machine. No frame scheduling
change is included.

An isolated optimized probe, linked against each same-toolchain Release library,
prepared 256 Triangle.glb instances in three batches of ten calls after a warmup
call. Batch mean preparation time was 202.736–217.093 ms before and 0.474–0.541 ms after. This supports the identified
shared-path cost, but it is a synthetic workload, separate from gameplay timings.

## MSVC benchmark test include correction — 2026-12-12

The [913192e matrix](https://github.com/NeightUp/Aster/actions/runs/48908858042)
completed with ten successful jobs and four failed Windows builds. All four logs
identify the same missing direct <string> include in FrameBenchmarkTests.cpp:
MSVC could not declare std::to_string. Linux/macOS Debug/Release headless and
graphics jobs and both sanitizer jobs passed, including the explicit native
benchmark checks. The original matrix as a whole failed.

The test now includes <string> directly instead of depending on another standard
header to include it. This changes no runtime behavior. Windows LLVM-MinGW
Debug and Release configure/build/CTest each passed all 105 tests after the fix.
The two-file diff was reviewed; formatting and git diff --check passed. The
541915d run was superseded/cancelled when the reviewed optimization was pushed;
its partial results are not a full matrix pass. The subsequent complete 7be770e
matrix passed all 14 jobs, including the corrected MSVC tests.

## Bounded runtime scene measurements — 2026-12-11

Windows Debug and Release configure/build/CTest passed all 105 tests, including
24 explicit GPU tests on the GTX 1660 SUPER. After the final framebuffer-capture
and naming refinements, the three benchmark tests passed again in Debug; the
full Release run includes those refinements. The first Debug compilation exposed
a missing C++20 requirement on the independent statistics test target; that CMake
requirement was corrected before the successful runs. Formatting, actionlint,
Python compilation and git diff --check passed. Native CI for this increment
is pending; local Khronos layers are unavailable and NVRHI validation is enabled.

Nine sequential Release runs measured 240 frames after 16 warmup frames each,
with fixed empty input, offline audio and a 1280x720 framebuffer. All completed
with no stderr diagnostics or deferred presentations. EngineValidation/BlockFall
ran 256 simulation steps; Graphics has no simulation systems and reported zero.
Raw console reports are retained under ignored build/performance-local. These
are CPU wall intervals including driver/display pacing, not GPU timestamps.

| Scene (three runs) | Frame mean range (ms) | Frame P95 range (ms) | Update mean range (ms) | Present mean range (ms) |
| --- | --- | --- | --- | --- |
| EngineValidation | 16.755–16.897 | 17.748–18.591 | 3.411–3.498 | 13.244–13.406 |
| BlockFall | 24.714–26.123 | 27.114–33.262 | 23.524–24.791 | 1.078–1.310 |
| Graphics | 16.666–16.682 | 17.540–17.743 | 0.002–0.004 | 16.645–16.662 |

The repeat runs identify BlockFall update work as a candidate for finer profiling;
they do not isolate a particular function or establish a renderer speedup. The
other scenes spend most of their interval in presentation/pacing. No scheduling
or simulation optimization is included in this increment. Review covered bounded
storage, rejected-record recovery, fixed-input lifetime, actual rendered extent,
normal-mode behavior, shutdown reporting, strict CLI parsing and test isolation.

## Publisher validation deferred by the user — 2026-12-11

The user has no macOS machine and explicitly deferred actual Developer ID
signing/notarization validation until later. They may arrange testing with a
friend who has a Mac. Existing native/ad-hoc CI results remain valid within their
recorded scope; they do not establish publisher-signed downloaded delivery.
This deferral does not pause engine development. A later test session needs a
fresh matching build and appropriate publisher credentials in addition to a Mac.

## Native signed archive and cross-host verification — 2026-12-11

All 14 jobs for [592f45c](https://github.com/NeightUp/Aster/actions/runs/48784655139)
passed, including both sanitizer jobs, native headless configurations, Windows
graphics builds/packaging, Linux strict-Khronos Debug/Release graphics and clean
runtime containers. Both macOS graphics configurations passed version-3 ad-hoc
archive creation, native verification after ZIP extraction,
resource-tamper rejection/restoration, direct game startup and LaunchServices.
Both actual signed QA ZIPs were retained successfully for seven days. The GUI
context ownership test also passed in both macOS configurations; the older
intermittent editor failure remains undiagnosed.

The actual macOS Debug signed and paired unsigned artifacts were downloaded
through the GitHub connector and verified on Windows without executing either
binary. The signed package contains 40 payload files and two original SDK binary
hashes. Both source hashes exactly match the runtime/MoltenVK payload hashes in
the paired unsigned archive. Copies are retained under ignored build/review.
These are real native-produced artifacts, separate from the portable opaque
fixture tests. Developer ID execution, notarization and downloaded-package
Gatekeeper acceptance still require a real publisher setup and remain unverified.

## Signed macOS archive format — 2026-12-11

Version-3 application archives now preserve original SDK binary provenance,
record final signed payload hashes and include the native resource seal.
CLI signing is explicit and macOS-only; unsigned formats remain unchanged.
Ad-hoc QA is offline. Developer ID creation requests secure timestamps and
hardened runtime, then tests Apple Developer ID certificate-chain and Team ID
requirements on the application and libraries. Native verification uses a
bounded private copy, validates before extraction, and optionally pins a
publisher Team ID. It does not launch the application or submit notarization.

Portable application fixtures passed signed round trips, unchanged source SDK/
unsigned archives, provenance/metadata tampering, native-verification extraction
cleanup, expected-publisher rejection and failure after staged binary changes.
Mocked command checks cover inside-out order, timestamp/runtime policy and
explicit Apple-chain/Team-ID requirements. These mocks establish no signature
validity. The actual signed-ZIP/restore/direct/LaunchServices check is configured
for macOS Debug/Release; native results remain pending. Debug and Release
configure/build and all 102 local CTest entries passed in each preset, followed
by final focused application-export checks against both builds. Python syntax,
actionlint and git diff --check passed. Review covered source provenance,
signature policy, private-copy ownership, extraction validation, final hashes,
no-overwrite publication and temporary-resource removal before sealing.
Signed universal binaries are explicitly rejected until every slice has policy
checks; this does not affect unsigned export compatibility. Actual Developer ID
execution and notarization require a publisher setup and remain unverified.

## Observed signing compatibility matrix — 2026-12-11

All 14 jobs for [3c4a322](https://github.com/NeightUp/Aster/actions/runs/48779208757)
passed, including both sanitizer jobs, all headless configurations, Windows
packaging, Linux strict graphics/clean container and macOS Debug/Release.
Both macOS jobs passed disposable-copy ad-hoc signing, resource-tamper rejection,
restoration, direct loader/game startup and LaunchServices. This does not validate
the later version-3 archive implementation or GUI context ownership changes.

## GUI renderer context ownership — 2026-12-11

GuiRenderer now rejects construction without a current ImGui context or when
that context already has a renderer. Draw/readback operations require the
captured owning context, and Draw rejects missing command/framebuffer pointers.
These checks throw in Release, before ImGui assertions or pointer access.
Destruction selects the still-live owning ImGui context, clears only its renderer
state, and restores the caller's previous context. Both the graphics device and
ImGui context must outlive the renderer; scene/GUI access remains on its owner
thread and graphics frames remain serialized.

The viewport GPU test now exercises missing/duplicate contexts, wrong-context
draw/readback rejection, destruction while a second or no context is current,
preserved foreign-context state and normal rendering after cleanup. Debug and
Release configure/build and all 102 tests passed in each preset; the final
null-context case additionally passed a focused Debug rebuild/recheck. All used
the local GTX 1660 SUPER with NVRHI validation; Khronos layers remain unavailable.
Whole-diff review, repository C++ formatting and git diff --check passed. Native
Linux/macOS coverage subsequently passed both configurations for 592f45c. This
is an independent API ownership fix, not a diagnosis of the earlier intermittent
Windows editor failure.

## Observed presentation native matrix — 2026-12-11

All 14 jobs for [0d5dac6](https://github.com/NeightUp/Aster/actions/runs/48775365222)
passed. This includes both sanitizer jobs, all native headless configurations,
Windows graphics builds/packaging, Linux strict-Khronos Debug/Release graphics
and clean-runtime container startup, and both macOS MoltenVK graphics jobs.
The expanded 96-frame graphics-completion query test and callback failure,
recursive-call, bounded-retry, recreation and resize checks passed natively on
Linux/macOS as well as locally on Windows. Later ad-hoc signing checks have
separate pending hosted validation.

## macOS ad-hoc signing compatibility — 2026-12-11

The export smoke has an explicit macOS-only ad-hoc signing mode, configured
for both loader-only and full-game startup in Debug/Release graphics CI.
It signs a detached application copy inside out, verifies nested code strictly,
requires a changed AsterGame.json resource to fail verification with status 1,
restores its bytes, re-verifies and launches directly and via LaunchServices.
The original export ZIP is reverified and remains unsigned/SDK-bound.
This validates packaging compatibility only, without identity credentials,
notarization, quarantine checks or publisher signing support.

Portable orchestration checks passed for copy ownership, no-overwrite behavior,
command ordering, metadata restoration after verifier failures/timeouts and
rejection of status 0/2 as a claimed tamper failure. Windows rejected the explicit
mode before filesystem changes. Python syntax, actionlint and git diff --check
passed. Debug and Release configure/build and all 102 CTest entries passed in
each preset. Whole-diff review covered copy ownership, native command order,
exception restoration, explicit mode validation and unchanged archive publication.
Actual macOS signing remains pending hosted validation; portable mocks do not
establish signature or native startup correctness.

## Interactive BlockFall review — 2026-12-11

The Release runtime from 0d5dac6 launched the authored BlockFall scene without
the development toolchain PATH, using offline audio on the GTX 1660 SUPER.
Computer-use screenshots confirmed the board, landing ghost, next-piece preview,
score and instructions at the initial size and maximized. P displayed the pause
panel, R restored the seeded starting game, and Space locked a piece and visibly
updated the score. This review did not establish physical arrow-key behavior.
The Release editor also opened this project without saved layout preferences;
its authored camera, isolated Play, Pause, one-tick Step (989 to 990) and Stop
were checked through the GUI. Stop restored the original 25-entity authoring
scene. The editor exited with status 0 and empty stderr.
The runtime process exited normally after 2,267 presented frames and 3,670 fixed
steps, with empty stderr. A separate --loader-test also returned success without
the toolchain environment. These local observations do not replace native
Linux/macOS or downloaded-package Gatekeeper/signing validation.

## Graphics submission completion — 2026-12-11

Present now waits for the exact NVRHI graphics submission value using the
backend-owned Vulkan timeline semaphore. The pinned backend signals that value
in the same submission as the command buffers. A zero submission, missing
semaphore or unsuccessful native wait throws in Release as well as Debug.
The public callback-resource completion contract remains synchronous, while
queued presentation no longer requires a device-wide idle on every frame.
Per-image presentation semaphores, graphics-completed acquire semaphore reuse,
and device-idle resize/shutdown/interrupted-recording cleanup are preserved.
This does not introduce overlapping graphics frames or establish a speedup.

The presentation GPU test now runs 96 frames and polls an NVRHI completion query
immediately after each Present, without an additional wait. Existing exception,
retry, context recreation and resize checks remain in the same captured process.
Debug configure/build and all 101 tests passed on the local GTX 1660 SUPER with
NVRHI validation; local Khronos layers remain unavailable. Release configure/build
and all 101 tests also passed. Whole-diff review covered submission identity,
callback resource lifetime, semaphore reuse, failure propagation and teardown.
Repository C++ formatting and git diff --check passed. The headless core is
unchanged; Linux/macOS strict/native checks and sanitizers remain pending CI.

## Observed escaped-asset native matrix — 2026-12-11

All 14 jobs for [470a390](https://github.com/NeightUp/Aster/actions/runs/48702839379)
passed, including both sanitizer jobs, native Debug/Release builds, Windows
packaging-only escaped-asset checks and Linux/macOS exported GPU startup.
Presentation failure protection below has separate pending hosted validation.

## Presentation failure and recursive calls — 2026-12-11

An acquired swapchain image was retained when a frame callback threw, without a
guard against repeated Present attempts. The new regression failed against the
previous code at its retry-rejection assertion. Presentation now enters a fault
state on native/frame exceptions and rejects subsequent calls before acquisition
or callbacks. Input-only validation remains repairable. Recursive Present calls
are rejected before native work; callers may catch that logic error within the
original callback and complete normally. Original std/non-std exception types are
re-thrown. Minimized/out-of-date handling and serialized scheduling are unchanged.

The hidden-window GPU test exercises scene/overlay failures, bounded retries,
recursive calls in both callback roles, input recovery, clean context recreation
on the same window and resize. Its parent captures diagnostics through process
exit, including errors emitted during teardown. The interrupted recording path
still closes/submits/waits/collects before context destruction. This follows the
[Khronos swapchain lifetime rule](https://docs.vulkan.org/refpages/latest/refpages/source/vkDestroySwapchainKHR.html)
requiring outstanding acquired-image operations to complete before destruction.
It does not diagnose the earlier intermittent editor failure or add pipelining.

Debug configure/build and all 101 tests passed; the strengthened final callback
cases then passed a focused Debug recheck. NVRHI validation ran on the local GTX
1660 SUPER; local Khronos layers remain unavailable. Release configure/build and
all 101 tests passed. The final stricter teardown wrapper passed in both presets
with the workspace toolchain environment. A direct invocation without that PATH
exited with STATUS_DLL_NOT_FOUND (0xC0000135): import inspection confirmed the
development test needs libc++.dll/libunwind.dll. Restoring the toolchain PATH
resolved it; this was not a reproduced native graphics crash.
The unchanged core previously passed 76 headless tests. Linux strict-Khronos and
macOS native checks are configured separately; hosted results are pending.

## Exported escaped-asset validation — 2026-12-10

A dedicated private project now exercises escaped glTF property/extension keys,
quoted names and Unicode/surrogate resource filenames through export planning,
staged decode, ZIP verification and standalone runtime startup. Scene creation
and edits use AsterSceneTool's shared document model. Its Lua OnCreate/OnUpdate
assert the UTF-8 mesh reference/index, and source bytes must stay unchanged.
The reusable export smoke accepts explicit argv without changing normal CLI use.
Package-only checks return after archive verification, and loader-only checks do
not run gameplay; both reject GPU-validation requests. Hosted Windows uses the
provider-independent packaging mode; Linux/macOS full presentation is configured
in both configurations. This configuration is not an observed native pass.

The focused Debug exported game passed, including the flat application-layout
fixture and unrelated-CWD startup. Debug and Release configure/build and all 100 tests passed in each preset.
Package-only and loader-only modes passed, followed by a focused final Debug GPU
recheck. Six invalid mode combinations returned status 2 before fixture creation.
The preceding engine source passed all 76 headless tests. Python syntax,
actionlint and git diff --check passed. Entire-diff review covered shared-model
authoring, source ownership, mode/validation separation, reused launch cleanup,
per-platform CI capability and Debug/Release path propagation.

## Observed portable UTF-8/export matrix — 2026-12-10

All 14 jobs for [5e1d5bb](https://github.com/NeightUp/Aster/actions/runs/48697635326)
passed, including Debug/Release graphics on all three OSes, Linux clean runtime
startup and both sanitizers. This includes the portable UTF-8 validator, export
startup envelope checks and PNG watchdog. The preceding 62e6d81 run was
superseded/cancelled by the newer commit; its partial results are not a full pass.
The later glTF URI/JSON decoding and escaped export fixture changes have separate
pending hosted checks.

## glTF JSON string decoding — 2026-12-10

The pinned cgltf parser retains raw JSON escapes in its string fields/property
lookups. A regression control linked against the previous importer rejected the
new valid escaped-key source with glTF parse error 4. The adapter now streams
canonical UTF-8 JSON through the existing JSON parser before cgltf, including
GLB JSON chunks. This resolves Unicode surrogate pairs and escaped property keys
before interpretation; the remaining ASCII name/URI escapes are decoded after
parsing. Actual NUL strings/keys, malformed UTF-8/surrogates and nesting beyond
256 are rejected. Correctly escaped literal backslash-u0000 text is preserved.
Both source and normalized output stay within 64 MiB; normalized parser/BIN input
has explicit RAII ownership and remains charged to the cgltf allocation budget.
Canonicalization uses separate bounded buffers/parser string scratch, not a DOM.
GLB version/total/JSON lengths and alignment are checked before indexing; binary
chunks retain their original bytes. No source file is rewritten.

The new Assets.GltfJSON test passed its focused Debug check, alongside the prior
importer suite. It covers JSON scalar types/escaping and exact 64 MiB/depth bounds,
GLB length failures and binary preservation, actual imports with escaped keys,
BMP/astral filenames, names/quotes/backslashes/control escapes, escaped data-URI
slashes and an escaped required material-extension key. It checks source/model
preservation, rejection/recovery and composition with the percent-NUL guard.
Debug and Release configure/build and all 99 tests passed in each preset;
all 76 headless tests passed. Hosted validation is pending.
Entire-diff review covers SAX string lifetimes, byte/depth bounds, GLB alignment
and length arithmetic, parser/BIN ownership, single JSON/URI decoding and source
preservation. C++ formatting and git diff --check passed.

## glTF external URI truncation — 2026-12-10

A regression test against the previous importer accepted Triangle.bin%00ignored
by loading the real Triangle.bin. The preflight now rejects percent-decoded NUL
bytes and incomplete/nonhexadecimal escapes before any external buffer/image
load. Tests put real resources at the truncated and malformed literal filenames,
so rejection cannot be attributed to a missing file. Valid encoded spaces,
mixed-case UTF-8 escapes and a literal %00 filename through %2500 still load.
Data URIs retain their separate base64 path, and canonical root confinement is
unchanged. Parsed ownership already guards every preflight exception.

Debug and Release configure/build and all 98 tests passed in each preset; all 75
headless tests passed. The original regression failed before the fix, then the
expanded importer test passed. Review checked single percent decoding, complete
bounds before hex indexing, both resource kinds, read-only source handling and
RAII cleanup. Formatting and git diff --check passed. Hosted coverage is pending;
JSON string-escape normalization is separate follow-up work.

## Portable asset-path UTF-8 validation — 2026-12-10

The previous public ValidateAssetPath accepted malformed UTF-8; a separately
compiled regression control failed the new rejection test against that source.
The core validator now checks Unicode scalar encoding before filesystem
conversion/serialization, without adding a platform or editor dependency. The
rules follow [RFC 3629](https://www.rfc-editor.org/rfc/rfc3629): reject overlong
forms, stray/missing continuation bytes, surrogate scalars and values above
U+10FFFF. The existing 4096-byte, reserved-name, segment and ASCII control rules
remain in force. No Unicode normalization or filesystem operations are added.

Assets.PortablePaths checks every pair of non-ASCII bytes (16,384 combinations),
valid scalar boundaries on both sides of the surrogate range, malformed 3/4-byte
forms and byte/NUL limits. Debug and Release configure/build and all 98 tests
passed in each preset; all 75 headless tests passed. Existing POSIX asset-browser tests also
exercise native malformed filenames when the filesystem permits their creation.
They remain distinct from this no-I/O validation test. Entire-diff review checked
byte bounds before indexing, unsigned scalar arithmetic, exact Unicode ranges,
Release-mode rejection and unchanged path/ownership rules. Repository C++
formatting and git diff --check passed; hosted validation for this change is pending.

## Export startup metadata verification — 2026-12-10

A regression control confirmed the previous flat-package verifier accepted a
hash-consistent archive with AsterGame.json equal to an empty array. Verification
now checks the bounded UTF-8 startup envelope for both package versions: exact
fields, integer version, name byte/control limits, portable start-scene path and
an exact entry beneath Content. It also rejects file/directory ancestor conflicts
using the same Unicode-normalized case key as duplicate-file checks. These checks
do not deserialize scenes/assets; creation retains shared engine validation of
both source and staged content, without bypassing document ownership/history.

Shared flat/application tests build 70 tampered archives with recomputed hashes,
covering field/type/version errors, duplicate JSON keys, UTF-16/invalid UTF-8,
Unicode name byte limits, oversized metadata, missing/escaping/case-mismatched
start scenes and ancestor conflicts. Rejected archives remain byte-for-byte
unchanged. Valid UTF-8 BOM input, 256-byte names and exactly 64 KiB metadata are
also checked. Debug and Release configure/build and all 97 tests passed in each
preset; all 74 headless tests passed. Both export tests were rechecked in
Debug/headless after adding valid boundary cases; Release included them in its
full pass. Hosted coverage for this change is pending. Python syntax, repository C++ formatting and git diff --check passed.
Entire-diff review covered bounded reads, strict JSON types, UTF-8 byte limits,
exact content membership, both package layouts, immutable verification and the
unchanged engine-backed create path.

## PNG client timeout diagnostics — 2026-12-10

The unchanged PNG client passed its hosted Windows Release retry, leaving the
original 30.71-second timeout unexplained. Its test now schedules a standard-library
[faulthandler watchdog](https://docs.python.org/3.9/library/faulthandler.html#faulthandler.dump_traceback_later)
to print thread stacks after 20 seconds, before the existing 30-second CTest limit.
The encoder import occurs inside that diagnostic interval, and the watchdog is
cancelled on completion/failure. No retry, deadline increase or PNG assertion
change is introduced. This is diagnostic coverage, not a claimed timeout fix.
Focused PNG-client CTest checks passed in Debug, Release and the graphics-disabled
build; Python syntax and git diff --check passed. An isolated child-process
experiment delayed the first encode by 20.2 seconds: the expected stack appeared
before the unchanged deadline, then all original PNG assertions passed (20.43
seconds total). The encoder itself was not modified. Review covered diagnostic
interval/import placement, stderr lifetime, cancellation and unchanged outcomes.

## Windows application manifests and deep file I/O — 2026-12-10

A full-editor LLDB stress run reached export but failed when its nested staging
path crossed MAX_PATH. The machine already had LongPathsEnabled=1; the MinGW
application executables had no manifest resources. Per-application longPathAware
manifests are now embedded in the editor, runtime, scene tool and core validation
program, with no registry changes. MSVC uses CMake manifest merging; MinGW uses
RC resources. Compile warnings retain C/C++ scope and do not reach windres.

The initial native manifest test passed for all four Debug applications, then
created/validated/exported an actual 362-character project pathname through the
shared document/export model. A short runtime executable also loaded a scene at
a 418-character pathname, presented eight frames and updated its script on the
GTX 1660 SUPER, with silent/offline audio.

A separate attempt to run the graphics binary itself from an overlong extraction
path failed with 0xC0000409 after window creation and before Vulkan readiness.
An owned LLDB headless reproduction stopped at the same 0xC0000409 in
`nvoglv64.dll` during `vkCreateInstance`, without creating a window. Its stack
also included the Vulkan loader and capture hooks; private driver symbols were
unavailable. A separate child-only run with `VK_LOADER_LAYERS_DISABLE=~implicit~`
still exited with 0xC0000409. A logged control confirmed the loader disabled
implicit layers and set up the application/loader/driver chain without layers.
The filter follows the [Khronos loader documentation](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/docs/LoaderLayerInterface.md).
This does not identify the precise private driver
failure or establish behavior on other drivers. No system settings were changed.
The Vulkan provider adapter now
rejects Windows executable pathnames of 260 or more UTF-16 code units before
loading the provider; the CPU native test checks that controlled diagnostic with
--loader-test. File-I/O support is separate from this graphics constraint and
from Windows shell/launcher limits. A verified real-game export with a deeply
nested start scene passed in the explicit GPU suite. Windows Debug/Release
configure/build and all 97 tests passed in each preset; all 74 headless tests
passed. The controlled long-executable rejection passed in both graphics builds.
The resource-ownership check was rechecked in all three builds after adding an
explicit FreeLibrary result check. Entire-diff review covered application opt-in,
CMake 3.25 manifest handling, RC/compiler-option scoping, shared document/export
validation, guarded Vulkan startup, explicit native executable selection and
owned test fixtures. C++ formatting, Python syntax, actionlint and git diff --check
passed. Hosted MSVC manifest merging/resource inspection and actual deep project/export
checks passed in Windows Debug and Release for 33d4ab7, including both graphics
configurations. All 14 jobs for
[33d4ab7](https://github.com/NeightUp/Aster/actions/runs/48693259357) subsequently
passed, including both Linux/macOS graphics configurations, clean Linux runtime
checks and both sanitizers. These results precede the new startup-verifier checks.
The host policy is queried without modification.

## Debugger and PNG-client follow-up — 2026-12-10

The unchanged full editor smoke stalled after LLDB attach inside the managed
Windows sandbox. Read-only readiness experiments still reached their deadlines;
a diagnostic interrupt did not produce a usable new stack before cleanup. No
readiness retry or engine timeout change was retained. Outside that sandbox the
full smoke passed, including an unchanged-script control. This distinguishes an
observed debugger-environment limitation without proving its internal cause or
fixing the earlier intermittent editor failure. A deeper subsequent batch reached
export and exposed the path issue recorded above; it was not a successful 20-run
stress batch. All involved editors/debuggers were test-owned and cleaned up. After the manifest
fix, a new batch using the same deep-directory structure passed all 20 complete
LLDB editor sessions outside the sandbox (10 Debug, 10 Release). Each exercised
inspection, edits, conflicts, history, play/input/audio controls, project creation,
real ZIP export and owner-thread shutdown. No original editor crash was reproduced;
these successful sessions add evidence without assigning it a new root cause.

The expanded 376a52e matrix initially passed 12 jobs; Windows Release timed out
at the unchanged PNG client test (30.71 seconds, no failure stack), and macOS
Release graphics was cancelled with no steps. Twenty unchanged local PNG-client
repetitions passed. The two hosted jobs were requested again after the run ended;
both retries succeeded. All 14 hosted jobs for
[376a52e](https://github.com/NeightUp/Aster/actions/runs/48659145691) passed, including
Debug/Release graphics on all three OSes, Linux clean runtime checks and both
sanitizers. The original timeout remains unexplained; the retry is not a claimed
fix. The Windows manifest/path changes subsequently passed all 14 jobs for 33d4ab7.

## GCC export-test shadow warning — 2026-12-10

Both Linux sanitizer builds for 4712e3a stopped before tests: GCC rejected the
new export-job test lambda parameter named arguments because it shadows main's
owned argument vector under -Werror=shadow. The Windows Clang build accepted it.
The lambda parameter is now toolArguments; behavior and production code are
unchanged. Local Debug/Release configure/build and all 95 tests passed in each
preset; all 73 graphics-disabled tests passed. Entire-diff review, repository C++
formatting, workflow lint and git diff --check passed. Both GCC sanitizer rechecks passed in the full 14-job 376a52e matrix. The failed sanitizer jobs do not establish a runtime
sanitizer failure or pass.

## Configured Release graphics matrix — 2026-12-10

The graphics workflow now selects Debug and Release for each of Windows, macOS
and Ubuntu, carrying configuration through CMake, CTest, Windows multi-config
executable paths, SDK installs, exported-game smoke and retained artifact names.
Its six jobs retain a two-job concurrency bound and independent failures. The
existing six headless jobs and two sanitizer jobs are unchanged. Windows hosted
checks build/audit/package; real local Windows GPU validation is separate from
Linux/MoltenVK hosted GPU checks. This is configured coverage, not an observed
14-job pass at configuration time. All 14 jobs subsequently passed for 376a52e
after retrying Windows Release and the zero-step macOS Release cancellation.
Workspace-local actionlint 1.7.12 passed with optional
ShellCheck/Pyflakes disabled; git diff --check passed. Entire-diff review checked
matrix enumeration, single/multi-config paths, configuration propagation,
per-runner scratch isolation, unique artifact names, unchanged permissions and
source-only dependency caches. The preceding engine source passed 95 tests in
each local Debug/Release preset and all 73 headless checks; this workflow-only
change does not claim additional local GPU/platform coverage.

## Configured LaunchServices startup check — 2026-12-10

The macOS exported-game smoke now also invokes the exact extracted application
through [open](https://keith.github.io/xcode-man-pages/open.1.html), using a new
instance and waiting for termination. Separate bounded logs must contain the
runtime's loader or game/script completion markers; open's return code alone
does not report the game's exit status. The preceding direct launch still checks
its actual exit code. A timeout/failure cleans up only runtimes whose argument
list begins with the exact unique extraction executable path, using anchored
[pkill matching](https://keith.github.io/xcode-man-pages/pkill.1.html); no global
process-name kill or security-setting change is used. These runner-created
archives carry no download quarantine, so this does not establish Gatekeeper or
publisher signing/notarization behavior. Windows Debug/Release export rechecks
passed for both real games; these do not execute the macOS branch. Python syntax
and git diff --check passed. Review covered exact application targeting, new-instance
launching, separate completion/exit-status checks, bounded log reads, timeout
cleanup scope and literal extended-regex quoting. The macOS graphics job for
[4712e3a](https://github.com/NeightUp/Aster/actions/runs/48657340321) passed loader,
validation-game and BlockFall LaunchServices startup, including their preceding
direct launches, plus renderer/editor checks. This targeted result is not a full
matrix pass: both sanitizer builds for that source stopped at the separate test
shadow warning recorded above.

## Editor and agent bundle export options — 2026-12-10

The shared export job accepts optional owned bundle identifier/version values,
validates bounded ASCII syntax before starting a worker and passes explicit argv
to the packager. Omitted values keep existing defaults. The macOS export dialog
provides session fields, reset on project changes, without altering project or
recipe files. Revision-checked live export.start exposes the same options and
retains existing play/gesture/export guards. SDK capability is checked by the
packager; valid syntax does not imply a compatible target SDK.

Behavior checks cover invalid syntax/types/bounds, unchanged job identity/output
on rejection, exact argv forwarding, caller option changes after Start, agent
forwarding and unchanged document/history. The real editor smoke rejects invalid
options and, on macOS, exports/verifies explicit plist identity/version values.
Windows Debug/Release configure/build and all 95 tests passed in each preset;
the graphics-disabled build passed all 73 tests. Expanded identifier-only,
version-only and maximum-identifier checks were recompiled/rechecked in all three
builds. The live editor test passed with invalid-option rejection. Entire-diff
review covered schema/revision ordering, bounded matching, optional-value reset,
worker copies, explicit argv, project/history isolation and disabled GUI inputs.
C++ formatting, Python syntax and git diff --check passed. This Windows host
cannot establish physical interaction with the macOS-only fields. The macOS
graphics job for 4712e3a compiled that GUI branch and passed the real editor's
custom identifier/version export and plist verification. Its full matrix did
not pass because of the separate GCC test warning recorded above.

## macOS application ZIP assembly — 2026-12-10

New Darwin SDK metadata advertises application layout version 1 and its configured
minimum deployment target. The exporter selects a version-2 archive with the
executable in MacOS, MoltenVK in Frameworks and validated content/metadata/notices
in Resources. A bounded canonical XML Info.plist includes the game display name,
executable, identifier/version, high-resolution flag and SDK minimum OS. CLI
options set the identifier/version; legacy SDKs and other platforms retain flat
archives and reject bundle-only options. Unsigned output has no claimed publisher
authenticity; signing/notarization and Finder/Gatekeeper validation remain work.

Initial portable application tests passed using opaque executable/library fixtures
that are never run. They check Unicode/XML characters, exact layout and modes,
CLI options, deterministic output, invalid options/capabilities/minimum OS,
canonical plist/duplicate/binary/oversized rejection, renamed/outside-role files,
runtime/library SDK binding despite recomputed outer hashes, layout downgrade,
legacy compatibility, staged glTF dependency rejection and cleanup. Windows
Debug/Release configure/build and all 95 tests passed in each preset; the
graphics-disabled build passed all 73 tests. The expanded application test was
rechecked in each build after adding external-asset coverage. Review covered
layout version compatibility, metadata/canonical plist bounds and types, SDK hash
binding, staging confinement, no-overwrite publication and editor default export
integration. Python syntax, C++ formatting and git diff --check passed.
All 11 hosted jobs for [142dbea](https://github.com/NeightUp/Aster/actions/runs/48654852501)
passed: macOS bundled loader and actual application validation-game/BlockFall
presentation, all three platform matrices/graphics jobs, both sanitizers and the
clean Ubuntu runtime check. The macOS validation ZIP was retained as an internal
ARM64 Debug artifact. These direct executable launches do not establish
LaunchServices, quarantine or publisher signing behavior. Existing real export
checks now
require version 2 on macOS and launch the archive's actual executable directly
from a Unicode extraction path and unrelated CWD.

## Confined application runtime layout — 2026-12-10

The headless runtime-path adapter accepts absolute physical executable paths,
preserves flat SDK/package roots and recognizes standard .app/Contents/MacOS
executables. It requires a regular Info.plist and confined Resources/Frameworks
directories. Runtime startup uses Resources metadata/content; the macOS Vulkan
provider resolves the required library inside Frameworks without system fallback
for malformed applications. Returned paths own their data; filesystem writers
are not locked out, and plist contents/signing are not validated by this adapter.

Windows Debug/Release configure/build and all 94 tests passed in each preset;
the graphics-disabled build passed all 72 tests. A final Debug recheck passed
both exported-game tests after expanding the fixture to all non-container hosts.
The real exported validation game and BlockFall ran from Unicode application
layout paths and unrelated working directories, using Resources metadata/content.
Filesystem tests cover flat/application discovery, owned paths, malformed roots,
missing/non-directory resources and confined metadata/library resolution.
POSIX symlink checks and the macOS Frameworks provider fixture await hosted
execution for this change. Direct executable checks do not establish Finder,
quarantine, signing or notarization behavior. ZIP export remains flat. Review
covered path confinement, existing flat startup, provider failure behavior,
ownership and platform boundaries; C++ formatting and git diff --check passed.

## Latest-source CI scheduling — 2026-12-10

Several older matrices accumulated queued macOS jobs while local development
continued. The workflow now uses the [documented Git-ref concurrency group](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax#concurrency)
with cancel-in-progress, so newer commits supersede older runs in the same
workflow/ref group. Separate branches/PR refs retain independent runs. Previously
started ungrouped runs are not retroactively members of this group. Earlier
zero-step runner cancellations remain unexplained; this policy is not a claim to
have diagnosed those cancellations. Windows actionlint 1.7.12 passed with optional
ShellCheck/Pyflakes integrations disabled. The MIT-licensed CLI is confined to
ignored .tools/actionlint-1.7.12; its Windows amd64 archive SHA-256 is
6e7241b51e6817ea6a047693d8e6fed13b31819c9a0dd6c5a726e1592d22f6e9,
verified before extraction/execution. Its bundled license was reviewed and kept.
No engine/runtime dependency or binary is committed. Review covered ref scoping,
unchanged permissions, matrix preservation and explicit cancellation reporting;
git diff --check passed. The preceding engine source passed all 93 Debug/Release
and 71 headless tests. All 11 hosted jobs for 507eecb passed, including macOS Debug/Release and
graphics, Windows/Linux graphics and both sanitizer jobs. This verifies the
committed engine source through that change; the application-layout adapter
above has its own pending hosted checks.

## Clipped hierarchy rows and literal names — 2026-12-10

The Hierarchy now draws through a pure ImGui panel adapter, using uniform row
clipping instead of processing the complete entity list each frame. It reads
the owned visible-scene snapshot, retains no references and selects by UUID.
Names use literal text with UUID-scoped selectable IDs, so ##/### markers do not
hide portions of names or merge their interaction identities. Disabled input
preserves selection; bounded root/count and frame/context checks work in Release.

Initial Windows Debug CPU-only ImGui checks passed with 10,000 entities and a
320-by-200 list window. Top, middle and bottom draws each submitted fewer than
30 rows, with bounded draw geometry. Tests selected repeated-name, untagged,
middle and final entities; retained offscreen selection; verified disabled input
and reselecting the same UUID; and checked hash-marker glyph geometry, empty
lists, malformed/oversized inputs and missing/ended context rejection. Windows
Debug/Release configure/build and all 93 tests passed in each preset; the
graphics-disabled build passed all 71 tests. Native inspection opened a separate
10,000-entity fixture, displayed both complete ##-prefixed names, selected distinct
UUIDs for them and paged the Hierarchy while preserving offscreen Inspector
selection. The editor closed cleanly and the scene SHA-256 was unchanged.
Review covered row geometry/clipping, literal text/UUID identity, selection,
disabled input, frame/root guards and the platform-free panel boundary. C++
formatting and git diff --check passed. Hosted checks for this increment remain
pending; local Windows checks do not establish other physical GPU support.

## Cached authoring and visible-scene snapshots — 2026-12-10

The shared document now prepares canonical text before publishing each scene
replacement and exposes a borrowed owner-thread snapshot for read-only callers.
History/gesture operations retain matching scene/text; project modified checks
avoid serialization. Loading compact input whose canonical form exceeds 16 MiB
now rejects before publication, rather than leaving a document that fails on Save.

The editor's owned text/JSON display cache keys both document and play revisions,
tick count and play/edit mode. Running ticks intentionally do not alter the
play-control revision; faults may change scene data without advancing ticks.
Hierarchy/Inspector and viewport share the cache, with a second refresh after GUI
edits. No scene handles/pointers or borrowed component references are retained.

Initial focused Windows Debug snapshot, document/history, project persistence,
maximum-count duplication and native live-editor checks passed. Dedicated checks
cover canonical input/output, owned Save versus borrowed text, no-op/rejected edits,
undo/redo, gesture preview/rollback/commit, duplication, move ownership, canonical
size rejection with redo preservation, running ticks, paused stability/step,
partial scene changes on script faults, Stop restoration and cache data surviving
source destruction. Final Windows Debug/Release configure/build and all 92 tests
passed in each preset; the graphics-disabled build passed all 70 tests. Review
covered canonical scene/text publication, history exception ordering, key
invalidation, borrowed/owned data lifetime, GUI refresh order and editor-only
dependency propagation. C++ formatting and git diff --check passed. Nine hosted
jobs passed for a1deb55, including both sanitizer jobs, Linux/Windows graphics and
macOS Release. macOS Debug/graphics were still queued at this observation.

## Entity duplication and bounded JSON parsing — 2026-12-10

Inspector and agent duplication call SceneDocument::DuplicateEntity, which copies
the serialized entity with a fresh UUID and publishes through one validated
Apply/history operation. All components/absence and asset paths remain intact;
global singleton/component limits reject the entire copy. Undo/redo and selection
use UUIDs, without retaining handles across document replacement.

Initial focused Windows Debug tests passed for nine-component copies, absent
components, fresh identities, undo/redo/branching, missing sources, gestures,
global conflicts, schema/revisions, play/export guards and live-editor selection.
The first test build exposed a string/JSON comparison in a new assertion; it was
corrected to extract the string explicitly. Native UI inspection duplicated the
throwaway tag-only entity, verified entity counts and selection after undo/redo,
saved the fixture and closed cleanly. Automated wheel/drag input did not scroll
the Inspector; clicking its scrollbar track did.

The added 100,000-entity boundary fixture timed out after 90 seconds while loading.
Stage output and a workspace-local LLDB attach identified the pinned nlohmann
callback DOM parser's end_object loop scanning the complete growing parent array
after each object. The owned probe was detached and stopped after diagnosis.
Shared input validation now uses the [public SAX interface](https://json.nlohmann.me/features/parsing/sax_interface/)
before ordinary DOM construction, preserving byte/depth/duplicate-key checks
without that filtering scan. Scene deserialization uses the same helper.
Dedicated checks cover primitives, malformed/trailing/comment/invalid-UTF-8 input,
escaped duplicate keys, sibling key reuse, exact depth boundaries and large arrays.
The corrected Windows Debug maximum-count duplication test passed in 7.11 seconds
with its original 90-second limit; the dedicated 20,000-object JSON test passed
in 0.48 seconds. Focused persistence/history/agent checks also passed. Final
Windows Debug/Release configure/build and all 91 tests passed in each preset;
the graphics-disabled build passed all 69 tests. Review covered complete copies,
UUID/handle ownership, history publication, busy guards, shared parsing errors,
decoded key/depth validation and runtime/editor boundaries. C++ formatting,
Python syntax and git diff --check passed. Ten hosted jobs passed for ab5d95e,
including both sanitizer jobs, Linux/Windows graphics and macOS Debug/Release.
macOS graphics was cancelled before execution; its requested retry is queued.

## Live-agent viewport navigation — 2026-12-10

The owner-thread live endpoint exposes the existing GUI orbit/pan/zoom controls
with bounded finite numeric deltas, document revision and gesture/export guards.
It preserves scene/history/selection and does not advance paused gameplay.
Authored camera preview ignores valid navigation. Rejected pans now preserve
the full editor camera rather than leaving partially updated orbit/zoom values.

Focused Windows Debug command, native live-editor and GPU gizmo checks passed.
Tests exercise schema/bounds/defaults, capability availability, stale revisions,
gestures, play, expected view matrices, scene-camera preservation, nonfinite
inputs and finite pan overflow. Live captures changed after each of orbit, pan
and zoom; the authoring scene/revision remained unchanged. Export-job checks
reject navigation before its callback and allow it again after cancellation.
Windows Debug/Release configure/build and all 89 tests passed in each preset;
the graphics-disabled build passed all 67 tests. Full diff review covered numeric
validation, camera preparation/publication, callback lifetime, busy guards and
runtime/editor separation. C++ formatting, Python syntax and git diff --check
passed. After retrying macOS Release, all eleven hosted checks passed for dbc7ffd,
including all graphics and both sanitizer jobs.

## Opt-in audible editor play — 2026-12-10

Play can explicitly select device output while retaining silent/offline defaults.
The GUI offers Audible play only while stopped; agent starts require explicit
audible=true and otherwise force offline mode independently of GUI preference.
Status reports output configuration, not inferred hardware audibility. Device
creation is lazy; a prior master pause applies at construction without briefly
starting output. Pause preserves per-voice state, paused steps keep device audio
suspended, Stop pauses before cleanup, and simulation faults release output.

Focused offline audio/world, play-session and agent-configuration checks passed.
Differential PCM checks verify that master pause does not advance the sound graph,
and that individually paused voices remain paused after master resume. Tests cover
lazy pause, fault release/rejection, invalid modes, silent agent defaults, explicit
opt-in, unsupported adapters and revision/gesture guards. Device-mode session
transitions without sources exercise routing/fault cleanup without opening hardware.
Initial Debug configure/build and all 89 tests passed. A final Stop-ordering review
added output pause before OnDestroy while preserving all cleanup attempts/errors.
Final Windows Debug/Release configure/build and all 89 tests passed in each preset;
the graphics-disabled build passed all 67 tests. The core validation scene now
exercises master pause/silence/resume and was rebuilt/rechecked in both presets.
The quiet manual fixture passed native silent-runtime smoke with peak 0.0075.
Native editor inspection verified the new control is visible and unchecked by
default. The user then enabled Audible play and confirmed hearing the tone and
that Pause, Resume and Stop all worked. The stopped editor closed cleanly.
Review covered master/voice state separation, lazy output, callback/thread
ownership, stop/fault cleanup, silent defaults, parameter preconditions and
module boundaries. Formatting, Python syntax and git diff --check passed.
This confirms the local Windows default-device editor preview; other physical
devices/platforms remain unverified. Ten hosted jobs passed for d8da9d4,
including all graphics and both sanitizer jobs. macOS Release was cancelled
before execution, including on its retry. The later dbc7ffd full matrix passed
with the audio implementation included; d8da9d4 itself has no full matrix pass.

## Transactional prefab authoring — 2026-12-10

The open project can insert rooted scene-format prefabs through the shared
document model, with fresh UUIDs and one history entry. The GUI Assets window
and live command call that operation; neither transport workers nor the browser
retain scene handles. Native combined-scene preparation stays on a disposable copy;
only SceneDocument::Apply publishes. A single array replacement supports the
full 1024-entity prefab limit within the command model's 1000-operation budget.

Focused model/agent tests passed for fields, offsets/absent transforms, UUID
identity, selection, undo/redo, empty prefabs, Unicode assets, maximum counts,
overflow, missing/malformed/escaping paths, global conflicts, stale revisions
and gestures. A shadowed local name was corrected before compilation passed.
Tests initially assumed finite maximum float offsets were invalid and that undo
cleared the stored selection UUID. Both assumptions were corrected: combined
overflow is rejected, and status hides a missing selection while retaining its
UUID for restoration. Windows Debug/Release configure/build and all 88 tests
passed in each preset; the graphics-disabled build passed all 66 tests. Native
GUI inspection selected the Unicode prefab asset, inserted both entities, verified
the first entity/transform in Inspector, saved the disposable test scene and
closed cleanly. Final empty-prefab/active-play command checks were added to the
focused agent checks and passed in both Debug and Release. Final diff review
covered root confinement, disposable preparation, atomic history, UUID selection,
component budgets, UI busy guards, empty/error behavior and module boundaries.
C++ formatting, Python syntax and git diff --check passed. After retrying the
cancelled macOS graphics job, all eleven hosted checks passed for 4063d93.

## Deterministic live-agent gameplay input — 2026-12-10

Paused play can advance one tick from an explicit input snapshot through the
shared PlaySession. A scoped restore preserves the borrowed physical input even
on script faults; supplied values are copied, not retained or consumed. The
endpoint validates bounded held/event lists, coordinates, scroll and focus
before invoking gameplay, with document/play revision and gesture/export guards.

Focused headless input-adapter and PlaySession tests passed, including short
press/release pairs, held-only buttons, maximum event counts, malformed input,
stale revisions, invalid play states, document preservation and fault restoration.
The native BlockFall endpoint moved its active piece from x=4 to x=5 and then
hard-dropped it for 36 points. Replaying either request was rejected. The captured
game image showed the locked cells/new piece; 41 simulation entities were present,
the authoring scene was unchanged and the editor closed cleanly.
An initial shadowed local name failed warnings-as-errors and was corrected.
A test initially expected CancelTransaction to preserve its revision; cancellation
intentionally replaces scene identity. The empty gesture test now commits no
changes and verifies the input command itself preserves revision/history.
Windows Debug/Release configure/build and all 87 tests passed in each preset;
the graphics-disabled build passed all 65 tests. Live editor checks verified
input reaching Lua, exactly one tick, stale replay rejection and physical-input
stepping afterward. Final review covered schema bounds, precondition ordering,
snapshot/physical-input lifetime, fault restoration, callback capabilities and
authoring preservation. C++ formatting, Python syntax and git diff --check passed.
Eight hosted jobs initially passed for 58c253f; the three macOS jobs were cancelled
before execution, with no job logs. Their retry completed successfully; all
eleven hosted checks passed.

## Bounded live-agent viewport capture — 2026-12-10

The editor thread reads the last tone-mapped viewport image through NVRHI staging,
with scoped mapping cleanup and nearest aspect-preserving sampling to at most
1024 * 1024 RGBA8 pixels. Owned base64 encoding builds without graphics. The
read-only endpoint preserves camera/document state and accepts no output path.
The Python client validates metadata/byte bounds and exclusively creates PNGs
with the standard library, including Unicode paths and no payload logging.

Initial Windows Debug encoding, GPU capture and real live-endpoint tests passed.
GPU coverage includes padded source rows, portrait/landscape downsampling,
unrendered/cleared images, size rejection and pixel ownership across resize.
An asymmetric triangle additionally checks top-left row orientation. CPU tests
cover base64 padding and maximum images; client checks cover PNG CRC, RGBA rows,
malformed input and refusal to overwrite. Live checks include play capture and
the actual CLI saving a PNG. Windows Debug/Release configure/build and all 86
tests passed in each preset; the graphics-disabled build passed all 64 tests.
Native BlockFall capture produced a correctly
oriented 558 * 342 PNG with 37 simulation entities; the editor closed cleanly
and the authoring scene was unchanged. A diagnostic console-print encoding
failure was corrected before repeating that check successfully.
Review covered GPU synchronization/mapping ownership, source/response bounds,
capability/parameter validation, sampling/orientation, PNG validation and
exclusive output, build boundaries and platform test registration. C++ format,
Python syntax and git diff --check passed. All eleven hosted jobs passed for
0101432, including Windows/Linux/macOS builds, Linux/MoltenVK graphics capture,
live-editor PNG output and both Linux sanitizer configurations.

## Windows listener shutdown diagnosis — 2026-12-10

During camera-preview validation, Debug passed all 83 tests but Release failed
Editor.AgentTransport during concurrent shutdown. The original CTest log was
preserved. Windows recorded STATUS_INVALID_HANDLE (0xc0000008) in ntdll, matching
the earlier editor shutdown signature. LLDB caught it on repetition 97: the
listener was in WSAPoll/GetHandleInformation through httplib's select_read and
accept_loop while the owner thread joined it from AgentServer::Stop.

The adapter now signals shutdown and lets the listener close its socket from
the task queue's idle/enqueue callbacks, outside polling. Stop joins before its
final cleanup call, including startup failures. A 10 ms idle interval services
the stop flag without traffic on every platform. The four workers/eight queued
sockets remain bounded; experimental keep-alive parking stays disabled. Tests
also cover 32 idle startup/sleeping listener shutdowns, alternating explicit
stop and destruction. A Windows SDK name collision in the initial test helper
was corrected before validation. Windows Debug/Release configure/build and all
83 tests passed in each preset with the final listener-thread close implementation.
The graphics-disabled Windows build passed all 62 tests. Five additional Release
live-editor edit/export/close repetitions passed with LLDB attached. All 100
ordinary Release transport repetitions and all 120 LLDB repetitions passed with
the final implementation. This exercises 7040 waiting requests and 7040 idle
shutdown rounds across those 220 runs. Ten hosted jobs passed for 3b87722,
including all graphics jobs and both Linux sanitizers. Its macOS Release job was
cancelled, so that run is not recorded as a full matrix pass.
The earlier editor crash has the same signature but no captured caller stack;
it must not be claimed independently diagnosed from that signature alone.

## Authored camera preview in the editor — 2026-12-10

Scene camera selection is shared by the GUI and revision-checked live-agent
adapter. It previews the first camera in the visible scene from copied camera/transform
values, updates across scene replacement, and falls back to the preserved orbit
view when no camera exists. Frame all selects the editor camera. View selection
does not edit the document/history and remains available during isolated play;
gestures/exports reject agent changes. Runtime/editor dependencies remain split.

Focused Debug headless agent, live editor and GPU viewport/gizmo tests passed.
Coverage includes mode capability/validation, unavailable adapters, stale writes,
gestures, play, document preservation, camera values surviving scene destruction,
replacement/removal, aspect changes and navigation suppression/validation.
Invalid camera/pose snapshots are rejected before replacing the cached view.
The test initially used an incorrect FOV member name; it was corrected before
the checks passed. Native Windows BlockFall inspection verified scene-camera
framing, focused gameplay movement, isolated Stop restoration and Frame all's
return to orbit view. The editor closed cleanly without saving changes.
Full validation encountered the transport failure documented above. After its
adapter change, Windows Debug/Release configure/build and all 83 tests passed in
each preset, including live-editor integration and real GPU camera/gizmo checks.
Final review covered camera ownership/validation, missing-camera fallback,
revision/gesture/play behavior, listener/socket lifetime and fixed queue bounds.
C++ formatting, Python syntax and git diff --check passed. Hosted outcomes are
recorded in the listener-shutdown entry above.

The exported BlockFall Release game also ran natively from a Unicode extraction
directory, with only System32 on PATH and an unrelated working directory. Its
window title was BlockFall, it rendered the game and exited cleanly. No startup
identity change was necessary; that behavior was already implemented.

## BlockFall end-to-end authoring example — 2026-12-10

A playable falling-block project uses public scene/Lua/input/rendering/audio and
export APIs, with no game-specific engine component. Aster-owned generated glTF
contains colored cubes, alpha-blended landing ghosts, a grid, geometric text,
score/line digits and status panels. Seeded bags and authored starting cells
support reproducible real-script gameplay checks through the shared PlaySession.

Focused Debug behavior/runtime/export checks passed. Gameplay checks cover
movement and walls, rotations, soft/hard drop, seven-bag uniqueness, pause/focus,
game-over/restart, one-through-four-row clears and visible score/line digits,
invalid starting levels, real imports/preflight and unchanged authoring state.
Initial test integration needed explicit JSON/component headers and the correct
MeshIndex field; those compile errors were corrected before the checks passed.

Native GTX 1660 SUPER inspection verified the board, palette, ghost, counters,
preview and pause panel. Thin grid lines, centered text, lighting and redundant
stationary scene writes were improved after inspection. A short native D tap
exposed gameplay's reliance on held state: press/release between fixed ticks had
been ignored. The script now consumes press edges; the exact case has a headless
regression and passed native movement, hard-drop/score and restart checks.
All three inspected runtime sessions closed cleanly with offline audio.
Windows Debug/Release configure/build and all 83 tests passed in each preset,
including the game and exported-game runtime checks. Final seed-grammar and
Unicode test-argument changes were rebuilt/rechecked in both configurations.
Generated geometry/scene/project/export files reproduced byte-for-byte; decoded
buffer lengths, all 25 authored entities and 32 generated meshes were reviewed.
Full diff review covered grid/rules, bounded entity ownership, short input edges,
HUD updates, validation/fault cleanup, seeded restart, asset provenance,
package manifests, CMake and platform checks. Formatting, generator syntax and
git diff --check passed. All eleven hosted jobs passed for ce3d221, including
the new game/runtime/export checks and both Linux sanitizer configurations.

All eleven CI jobs passed for each preceding physics/shutdown commit: f1f4210,
0024ab6 and 07a304a, including all three graphics jobs and both sanitizers.
These passing runs do not establish a cause or fix for either tracked
intermittent shutdown/transport failure.

## Concurrent transport shutdown coverage — 2026-12-10

The transport test now holds all four workers with queued owner-thread commands,
then alternates explicit Stop and server destruction over eight rounds (32
waiting requests). All clients must receive HTTP 503/shutdown; explicit stop
must drain the queue, reject further dispatch and tolerate repeated stop. Test
scope destroys the server before waiting client futures even when a check fails.
The focused Windows Debug transport test passed. This adds deterministic
lifetime/worker coverage for the unresolved shutdown investigations; no engine
fix is claimed. Windows Debug/Release configure/build and all 80 tests passed in
each preset. Full diff review checked worker/client lifetime, failure cleanup,
explicit/destructor stop ordering, response ownership and test bounds. Formatting
and git diff --check passed. Hosted checks for this expanded test remain pending.

The graphics-disabled Windows build also rebuilt and passed all 61 headless
tests with the complete sphere/body overlap and angular APIs from 0024ab6.

## Body-overlap gameplay snapshots — 2026-12-10

PhysicsWorld/Lua can query an entity's transformed collider, returning other
overlapping bodies once each in creation order. Source shape ownership survives
release of the read lock before the query; self is excluded. The sphere query
shares the same bounded collector/order mapping. Static/static, sensor and
sleeping geometry participate independently of solver collision-layer rules.
Upstream contact-listener review showed that Jolt removes contacts on sleep;
exposing those records as physical touching state would be misleading. This
geometric snapshot API intentionally leaves solver contact callbacks pending.

Focused Debug physics/core validation checks passed for all three source shapes,
sensor/static overlaps, transformed boxes, all 4095 possible other bodies,
settled bodies after 600 ticks, no query pose changes, invalid definitions and
repair, foreign/stale/replaced handles and Lua snapshots after entity destruction.
Both validation scenes exercise the new method; gameplay has 68 registrations.
Windows Debug/Release configure/build and all 80 tests passed in each preset,
including GPU, live-agent and exported-game execution. The validation script
contains all 67 named functions plus entity equality. Full diff review covered
retained shape ownership, released query locks, self exclusion, deterministic
bounded results, scene/handle lifetime and Lua unwinding. Repository formatting
and git diff --check passed. Hosted checks for body overlaps remain pending.
All eleven jobs for the earlier sphere-overlap commit cac5b02 passed, including
all platform/graphics and both sanitizer jobs.

## Angular gameplay controls — 2026-12-10

PhysicsWorld/Lua provide world-space angular velocity reads/writes and dynamic
angular impulses. Finite validation and speed/momentum bounds precede mutation;
static writes and kinematic impulses are rejected. Explicit angular velocity
overrides kinematic target auto-stop, matching explicit linear velocity, while
preserving the other current velocity. Results remain simulation state.
Tests cover sphere inertia, rotated anisotropic box inertia, dynamic rotation,
persistent kinematic rotation/target stopping/override, boundary values, rejected
inputs preserving velocity, foreign/stale/UUID-replaced handles and Lua
service/error handling. Both validation scenes exercise all three API additions;
there are now 67 registered gameplay names. Focused Debug physics/core validation
checks passed. Final Windows Debug/Release configure/build and all 80 tests
passed in each preset, including GPU, live-agent and exported-game checks.
The validation script contains every named API registration (66 functions plus
entity equality). Full diff review covered units, inertia/clamping, bounds before
mutation, scene/handle lifetime, target precedence and Lua dispatch/unwinding.
Repository C++ formatting and git diff --check passed. Hosted checks for angular
controls remain pending.

## Sphere-overlap gameplay queries — 2026-12-10

PhysicsWorld and Lua now expose bounded narrow-phase sphere overlap queries.
Owned results include solid/sensor bodies once each in entity creation order;
queries synchronize edits without ticking or changing scene poses. Tests cover
all 4096 bodies, all three collider shapes and motion modes, sensors, containment,
misses despite overlapping AABBs, rotated/mirrored/nonuniform boxes, entity
destruction/UUID replacement/removal, invalid definitions and repair, finite
radius/world bounds, unchanged authored poses, and Lua result/error handling.
Both the core validation scene and real EngineValidation game exercise the API.
The gameplay registration count is now 64, including entity equality.

Initial focused Debug physics checks passed after fixing the test's use of
pcall, which is intentionally unavailable in the bounded Lua environment.
One direct launch omitted the development DLL path and failed before test
startup; rerunning with the workspace toolchain on PATH executed the test.
Windows Debug and Release configure/build and all 80 tests passed in each preset,
including GPU, live-agent and exported-game startup. The additional core
validation-scene assertion was rebuilt/rechecked in Debug after that suite; the
Release suite included it. All 64 registration names were counted against the
validation game's API coverage. Full diff review covered bounds, stable ordering,
scene/handle ownership, query-only synchronization, Lua unwinding and tests.
Repository C++ formatting and git diff --check passed. Hosted platform/sanitizer
checks for the overlap change remain pending.

## Observed thread-sanitizer result — 2026-12-10

The corrected job for 4277e3e built instrumented dependencies/transport/export and
passed all three checks: Editor.AgentTransport, Export.BackgroundJob and the
deliberate-race probe. The probe requires a real data-race report and exit 66;
broken sanitizer startup is rejected. This establishes execution of the race
checks, not a fix for either intermittent crash. Twenty further normal Windows
Release live-editor edit/export/close repetitions passed without a debugger.
The c0000008 shutdown failure remains unresolved.
All eleven jobs for 4277e3e subsequently passed, including the three graphics
jobs, six platform/configuration builds, address/undefined sanitizers and
ThreadSanitizer. The overlap commit cac5b02 passed hosted address/undefined and
thread-sanitizer jobs; its other platform results were still pending here.

## Thread-sanitizer build integration correction — 2026-12-10

The first hosted thread-sanitizer job failed compilation in the physics adapter:
GCC diagnosed Jolt's fence-based RefTarget::Release as unsupported by TSan under
warnings-as-errors. The adapter had not selected Jolt's TSAN-specific acq_rel
reference-count path. The custom Debug preset now exports JPH_TSAN_ENABLED and
upstream's ReleaseTSAN allocator choices consistently through the Jolt target.
Warnings remain errors; the dependency pin and source are unchanged. The focused
transport/export tests do not establish concurrent physics support. The corrected
instrumented build/run is still pending hosted CI.
Local preprocessing confirmed the explicit empty macro selects the acq_rel path.
Windows Debug/Release configure/build and all 80 tests passed in each preset with
TSan disabled. Full diff review and git diff --check passed. The MSVC header
correction passed all Windows build/graphics jobs for f6c20e2.

Windows' filtered application crash record for the intermittent editor shutdown
reports exception c0000008 (STATUS_INVALID_HANDLE), faulting in ntdll.dll. The
matching archived report contains metadata but no dump/caller stack. This narrows
the failure category without identifying the responsible handle or module.

## Intermittent live-editor shutdown investigation — 2026-12-10

A subsequent Windows Release suite completed the live-agent operations/export,
then reported a nonzero editor exit during shutdown with no useful diagnostics.
The isolated retry passed. Ten debugger-attached repetitions also passed, followed
by a check that the debugger stayed attached until the native process exited.
This is an additional unreproduced shutdown failure; its cause is not known and
is not assumed to be the same as the earlier headless transport crash.

The harness now drains both output streams, reports native numeric/hex exit codes,
collects bounded synchronized/redacted diagnostics after cleanup, and detects
startup exit instead of waiting for an absent endpoint. Optional LLDB attachment
happens after normal driver/window startup and retains the native process as
the owner for exit checks and cleanup. Launching the graphics process directly
under LLDB failed to publish its endpoint; attaching after startup worked.
A syntax error while adding debugger cleanup was corrected before execution.
The final normal Windows Debug and Release configure/build and all 80 tests
passed in each preset. The intermittent failure remains unresolved despite
those successful checks; no engine shutdown fix is claimed.

CI for 60563b7 passed Linux/macOS headless/sanitizer/graphics jobs, including the
new transparency pixels and the macOS invalid-filename fixture correction.
Windows MSVC builds found a missing explicit string header in DrawOrderTests.
The test now includes its own standard headers; that correction needs hosted CI.

## Linux thread-sanitizer development preset — 2026-12-10

A separate 64-bit Linux GCC/Clang preset instruments agent transport/export-job
tests and their linked source dependencies with ThreadSanitizer. It is mutually
exclusive with the address/undefined sanitizer preset. The focused build selects
only those test executables and a standalone deliberate-race probe. Its Python
harness requires exit 66 and a real data-race diagnostic, rejecting runtime
startup/mapping failures instead of accepting a nominal sanitizer check.
The probe never links into engine/runtime code. Test execution stops a process
on the first report. A dedicated Ubuntu job is configured; its result is pending.

CMake parsed all configure/build/test presets, and local Windows checks verified
both unsupported-platform and incompatible-sanitizer configure failures. Standard
Windows Debug/Release configure/build and all 80 tests passed with the option
disabled. Full diff review, C++ formatting, Python syntax and git diff --check
passed. Instrumented
execution requires hosted Linux and has not been claimed as passed. This adds
diagnostic coverage for the earlier unreproduced transport crash, not a claim
that its cause has been found or fixed.

## Sorted glTF alpha blending — 2026-12-09

BLEND materials now compose in the linear HDR pass after opaque/masked geometry.
Owned primitive metadata carries preview-local indices, transforms and finite
bounds-center clip-depth keys; scene-wide stable sorting spans different model
assets. GPU pipeline state comes from retained validated materials, not advisory
sort metadata. Transparent fragments depth-test without writing depth, use
source-over color/alpha blending and skip shadow/SSAO depth. Opaque alpha remains
ignored and mask survivors remain opaque. Center sorting does not solve
intersecting/self-overlapping transparent triangles or translucent shadows.

CPU checks cover perspective/orthographic depth ordering, off-axis centers,
behind-eye centers, large finite arithmetic and invalid bounds/transforms. GPU
readbacks cover both model creation orders and near/far color swaps, opaque
background/foreground occlusion, mixed primitives in a single model and both
preview draw entry points. Alpha zero/one for all three modes, combined material/
vertex/texture alpha and exclusion from both depth passes are checked explicitly.
The focused Debug CPU/GPU transparency checks passed on Windows without device
errors. Final Windows Debug and Release configure/build and all 80 tests passed
in each preset, including export/relaunch of the extended validation scene.
All 61 headless tests passed. Repository formatting and git diff --check passed.
Full review covered global ordering, finite sort keys, retained preview ownership,
material-derived pipeline state, depth/shadow behavior, bounds and runtime export.
Desktop inspection showed both colored cards composited over the sphere and
background with the sphere still visible through them. All five authored
entities and the three editor panel headers were visible; the project closed
without a modified-scene prompt.

The integrated validation scene now adds Aster-owned overlapping cards generated
by GenerateTransparency.py, includes the glTF in its export recipe, and retains
all eleven component and all 63 Lua API checks with five authored entities.
Linux/macOS graphics CI explicitly runs the new pixel test. Cross-platform
transparency results remain pending.

CI for the preceding asset browser (8ef1509) exposed a test-fixture portability
failure in macOS Debug/Release: malformed UTF-8 names cannot be created there.
The fixture now accepts only EILSEQ/EINVAL rejection by the filesystem, still
checks skipped names when creation is supported, and keeps all four other
symlink/nonportable-name checks. Unexpected creation/write failures remain fatal.
The macOS correction passed both hosted Debug/Release jobs for 60563b7.

## Shared GUI and live-agent project asset browsing — 2026-12-09

ProjectAssets provides a read-only, owner-thread directory snapshot for the
dockable Assets window and assets.list agent command. It lists folders first,
then files, with portable UTF-8 project-relative paths and byte sizes. Navigation
rejects traversal and symlink directories. Listings skip/report symlinks, special
files and nonportable names. Directory entry/path-byte limits reject the whole
listing instead of returning partial results. Normal asset resolution remains
required when files are subsequently used; concurrent filesystem changes are
not locked out. The UI supports navigation, explicit refresh and copying paths.

CPU tests cover native Unicode paths, file sizes/order, empty directories,
traversal/missing paths/file-as-directory errors, the 1024/1025 entry boundary,
unchanged scene/revision/history, plus Unix symlink and invalid-name cases.
Agent checks cover parameter errors, metadata and unchanged document;
the real editor HTTP smoke verifies all six fixture files before scene editing.
Windows Debug and Release configure/build and all 78 tests passed. Desktop
inspection opened EngineValidation, navigated into Scripts, selected the Lua
validation script, verified its byte-size tooltip and relative path, copied that
path and pasted it into a draft field and the existing script inspector field.
Up returned to the project root and cleared selection. The project closed
without a modified-scene prompt. Review replaced filename-derived ImGui IDs with
bounded row IDs so names containing ### cannot override widget identity; the
final suite results are recorded below. No new runtime dependency or
engine component was introduced. Cross-platform results for this increment
remain pending.

All 60 tests passed in the Windows headless build. Final Windows Debug and
Release configure/build and all 78 tests passed in each preset after review.
Full diff review, repository formatting and git diff --check passed. Review
covered path confinement, bounded listings, owner-thread access, error cleanup,
filename/widget identity, shared agent semantics and runtime/editor separation.

## Headless layout validation boundary — 2026-12-09

After restarting the repaired editor, all three docked tabs were visible.
The user physically undocked/redocked Hierarchy and Inspector, moved Inspector
into the center group with Viewport, then returned it to its original group.
Both panels remained visible and usable throughout. This closes the requested
physical docking regression check.

Layout persistence/workspace code now lives in AsterEditorPreferences, linked
by the UI and CPU-only layout tests. Headless test builds compile pinned ImGui
core without the GLFW backend, NVRHI or Vulkan; the generated headless build
graph contains none of those dependencies. A fresh Windows headless configure,
target build and Editor.Layout check passed. Boundary regressions accept 256
dock nodes and 32 levels, and reject 257 nodes and 33 levels while preserving
the rejected file. The Linux sanitizer preset now includes the adapter and
instrumented ImGui core; the sanitizer job for f5516a0 passed hosted CI.

All 59 tests passed in the fresh Windows headless build. Windows Debug and
Release configure/build and all 77 tests passed in each graphics preset after
the target split, including GPU/editor/export/live-agent checks. Full diff
review, repository formatting and git diff --check passed. Runtime dependency
and installed-component checks passed; editor preferences remain excluded.

## Persistent layout and visible docking recovery — 2026-12-09

The user confirmed physical panel dragging worked, then reported that docking
Hierarchy and Inspector hid both panels, including after restart. Inspection
reproduced the saved dock tree underneath the full-width floating Scene controls.
The dockspace now occupies only the middle workspace, with fixed Scene and
Diagnostics bars. Keeping the old dockspace identity migrates existing trees.
Desktop inspection using the original preferences showed both recovered panel
headers. Reset workspace then restored visible Hierarchy, Viewport and Inspector
tabs, and orderly shutdown saved that arrangement. It does not edit scene data.

Versioned bounded preferences use native paths, explicit GUI-context ownership,
atomic publication and external-edit detection. Invalid/conflicting preferences
are preserved with a diagnostic. The docking parser rejects malformed IDs,
parent cycles/order, incomplete splits, unsupported fields and coordinate bounds
before passing a tree to ImGui. Tests cover save/reload, resized/reset workspace
bounds, Unicode filenames, context misuse, external changes/deletion, malformed
data/version/size limits, temporary cleanup and Unix symlink rejection. Smoke and
live-agent runs bypass preferences. Runtime packages exclude EditorResources.

An initial nested test-context helper used ImGui's restored current context
instead of the context returned by CreateContext, causing heap corruption in
the test. Explicit ownership fixed the helper; the roundtrip and context-misuse
checks now pass. A test-only narrow filename conversion also failed for Chinese
paths and was corrected to use PathToUTF8. Neither failure was treated as a pass.

Windows Debug and Release configure/build and all 77 tests passed in each preset,
including the GPU/editor/live-agent/export checks. Formatting and git diff --check
passed. Full diff review covers persistence publication, context lifetime, pinned ImGui
format validation, docking migration/reset, test isolation and runtime boundaries.
At 5003fd6, layout checks ran in graphics builds without creating a window or GPU;
the subsequent target split above adds them to headless sanitizer builds.
All ten CI jobs for f5516a0 subsequently passed, including Linux sanitizers,
Windows/macOS/Linux graphics, native packaging and clean Linux runtime startup.

## Background GUI and live-agent game export — 2026-12-09

The export dialog and export.start/status/cancel commands share an editor-owned
background job. Saved-project preflight stays on the owner thread; the worker
receives only owned paths/configuration. It stages a matching built SDK, runs the
existing validating packager and publishes without replacing an existing output.
RAII owns the exclusive work directory, including SDK and partial ZIP files.
Authoring/play are blocked during packaging; revision and fresh job-ID guards
protect agent controls. Cancellation and shutdown join the worker. Inherited
DESTDIR/CMAKE_INSTALL_MODE are cleared for the installer child.

Behavioral checks cover configuration bounds/relative paths, repeated jobs,
relative output, nonzero tool failures/partial files, cancellation/destruction,
stale job/revision guards, busy authoring controls and unchanged scene/history.
A publication race creates a destination after startup and verifies its bytes
survive. Invalid UTF-8 diagnostics initially broke successful status serialization;
the regression now passes with replacement characters and the failed-job state.
The live editor exports/verifies a Chinese-named ZIP with install redirects set,
preserves authoring state and leaves neither redirected SDKs nor job directories.

Windows Debug and Release configure/build and all 76 tests passed. Desktop use
created build/Gui-export-20261209-01.zip (21,364,896 bytes, SHA-256
ca723cd74ff9ffe19bc2a4a597b57735fe67249d52fa0de4e72bc053cebddb67).
Independent archive verification passed for all 36 manifest files. The extracted
validation game presented eight frames on the GTX 1660 SUPER, ran eight physics
steps and one Lua instance, and mixed offline audio with peak 0.025.
The editor displayed completion and closed with the project unchanged.

Full diff review, formatting and whitespace checks passed. Review covered worker
lifetime, owned cleanup, publication races, native paths, tool configuration,
installer environment and runtime/editor isolation. A relink briefly collided
with a still-running editor test; rebuilding after it exited succeeded. Final
builds/tests were sequential. All ten cross-platform export-job CI jobs for
1b4b7ed subsequently passed, including Linux/macOS graphics and Linux sanitizers;
earlier preflight (24ad90d) and process-runner (d53a3c3) CI jobs all passed,
including Unix descriptor/descendant checks and sanitizers. Synchronous preflight,
development-tool availability, external file changes and abrupt-exit cleanup
limits are documented in Export.md. This does not complete the full roadmap.

## Bounded editor tool processes — 2026-12-09

An editor-only process adapter now launches an absolute executable with owned
arguments, without shell parsing or PATH search. It captures/drains combined
stdout/stderr while retaining at most 64 KiB, supports stop tokens and deadlines,
and cleans up the direct child and its process group/job. Windows uses an explicit
inherited-handle list and creation-time kill-on-close job. The pinned MinGW headers
provide the job-list enum but omit its convenience macro; the adapter uses the
SDK's attribute-value expression. Unix uses spawn actions and an unreaped child
identity through group cleanup, with unrelated descriptors closed at spawn.

Windows Debug and Release configure/build and all 75 tests passed. New behavioral
checks exercise empty/quoted/backslash/Unicode/metacharacter arguments, a 512 KiB
output stream, nonzero exit, timeout, active/pre-start cancellation, invalid
arguments/executables and termination of a descendant before it can write a marker.
The Unix-only inherited-descriptor test and Unix implementation await CI.
Full diff review, formatting and whitespace checks passed. Review covered handle
and descriptor ownership, failed-spawn cleanup, PID reuse, pipe draining and
argument bounds. This trusted-tool adapter is not a sandbox or agent execution
endpoint; environment/CWD are inherited. GUI export job wiring remains pending.

The Unicode font increment (01ed35c) completed the full CI workflow successfully,
including Linux/macOS graphics, font integrity, sanitizers and clean Linux export.

## Editor and agent export preflight — 2026-12-09

The editor dialog and authenticated export.plan command now expose the shared
saved-project planner. A bounded recipe-file adapter is also used by the CLI;
GUI relative paths start at the project root, while CLI paths retain their
process-relative meaning. Tests cover missing/empty/malformed/oversized recipes,
embedded NUL rejection, file lists/byte totals, capability discovery, unchanged
document/revision/history and rejection of unsaved changes and active gestures.
The real editor transport also checks successful planning and busy rejection
during play. Planning does not execute Lua or create an audio device.

Windows Debug and Release configure/build and all 74 tests passed. Computer-use
validation previewed EngineValidation: eight files, two scene documents and
1,801,144 content bytes. Editing the recipe cleared the cached list; validation
of a missing recipe showed a recoverable error. The unchanged project closed
without a save prompt. Full diff review, formatting and whitespace checks passed.
Review covered editor/runtime separation, bounded reads and result invalidation.
Preflight is a point-in-time read, not a filesystem snapshot or ZIP publication.
GUI archive creation and this increment's cross-platform CI remain pending.

## Unicode editor font — 2026-12-09

The editor now bundles unmodified Noto Sans CJK SC Regular 2.004, pinned by
upstream revision, exact size and SHA-256, with its OFL notice. Download/cache
tests cover offline reuse, repair, truncated/oversized rejection and temporary
file cleanup. Rebuilding the editor restored a deliberately corrupted generated
font copy to the pinned hash. Runtime installation checks exclude editor data.

The GPU smoke verifies actual CJK glyph availability and rendered text pixels,
alongside clipping and blending. Initial new QA code incorrectly queried the
font after the frame ended; a guard isolated that failure. The corrected check
prepares geometry during the active frame and verifies it after normal Render
and texture upload, using the published platform texture list. Font bytes remain
owned through context destruction, and ImGui consumers share 32-bit character ABI.

Windows Debug and Release configure/build and all 74 tests passed. Computer-use
validation displayed Chinese path characters and opened the matching project.
Formatting and whitespace checks passed; full diff review covered font ownership,
exception cleanup, dependency/license pins, ABI propagation and runtime isolation.
Other scripts/emoji can still use fallback glyphs. Cross-platform results for this
font increment remain pending. The preceding Unicode argument and headless
inspection increments (72f8270 and 1c8ce83) both completed CI successfully.

## Unicode application arguments and project paths — 2026-12-09

A Windows CLI check reproduced silent replacement of a Chinese project name
with question marks. Runtime, editor and scene tool now read the native Unicode
command line and keep owned UTF-8 arguments; malformed UTF-16 is rejected before
project writes. CLI, GUI and agent filesystem text uses shared explicit UTF-8
conversion. Scene-tool error JSON replaces invalid diagnostic bytes rather than
throwing while reporting another error.

Checks cover Chinese characters, an emoji, spaces, quotes, trailing backslashes,
empty arguments, invalid native UTF-16, project creation and game-name export.
Exported games start from Unicode directories and load an explicit Unicode scene
path. The live editor test opens its initial project through a Unicode directory.
The first full run completed the editor workflow but failed printing its Chinese
scratch path through Python's Windows console encoding; its diagnostic now uses
ASCII escapes. The corrected Debug and Release configure/build suites passed all
72 tests; expanded emoji/space archive cases also passed focused checks in both.

Computer-use validation entered a Chinese-named directory in the GUI project
field and opened the correct project, starter camera and clean saved state.
The default font displayed fallback glyphs for CJK, but path data stayed intact.
Formatting, complete diff review and whitespace checks passed. Review covered
LocalFree ownership, strict conversion, empty/quoted argument handling, filesystem
root validation and retained runtime/editor boundaries. Cross-platform results
for this increment remain pending.

All ten jobs for 6798780 passed, including new project creation, Unix permission
failure cleanup, sanitizers, all three graphics jobs and clean Linux export.

## Complete headless component inspection — 2026-12-09

The new Tool.CompleteInspection regression failed against the previous scene
tool because inspection omitted serialized physics, scripting, audio and lighting
components. Inspection now derives names from the shared validated document
snapshot. Checks cover all eleven component types, entity UUID/order/name,
optional tags, input preservation and inspection with missing referenced audio
without opening a device or loading assets.

Windows Debug and Release configure/build and all 72 tests passed. Formatting,
complete diff review and whitespace checks passed. The preceding project-creation
increment's Unix cleanup and cross-platform CI results remain pending.

## Validated project creation and direct editor launch — 2026-12-09

ProjectDocument now creates a new directory containing a validated starter
camera scene, project manifest and export recipe. GUI, CLI and agent commands
use this operation. Coverage checks valid UTF-8 paths/names, invalid names,
missing parents, existing files/directories, gesture exclusion, unsaved-change
protection, fresh history, revision preconditions, selection clearing and CLI
creation followed by export/verification. The live editor integration creates
a Unicode-named project through the authenticated endpoint.

Windows Debug and Release configure/build and all 71 tests passed. The new
dialog was inspected and used through the computer-use skill to create/open a
project, showing its starter camera, clean saved state and success message.
The resulting manifest was checked on disk. The MinGW editor now links compiler
runtimes statically; PE import inspection shows only Windows/CRT system DLLs,
and direct desktop launching passed without a compiler PATH. Review covered
exclusive file creation, RAII cleanup, current-session preservation, UTF-8,
editor-thread command routing and runtime/editor dependency separation.
Formatting and whitespace checks passed. New Unix permission-failure cleanup
and cross-platform project-creation results remain pending in CI.

All ten jobs for 1241693 passed: Debug/Release on Windows, Ubuntu and macOS,
Linux address/undefined sanitizers, and all three graphics jobs. This includes
the preceding camera-lifecycle regression, concurrent transport coverage and
clean Ubuntu export startup. The earlier unreproduced transport crash remains
tracked; this CI result does not identify its cause.

## Camera lifecycle and concurrent transport coverage — 2026-12-09

The previous runtime reproduced a camera-lifecycle defect on the GTX 1660 SUPER:
Lua removed the active Camera during the first update and startup failed with
"Entity does not have this component". Runtime now resolves owned camera-value
snapshots after gameplay changes and for the audio listener. Headless checks
cover creation ordering, removal, fallback, identity transforms and snapshot
lifetime. The validation game removes/restores its camera across two ticks.
Debug and Release configure/build and all 71 tests passed with that regression,
including direct and exported-game GPU startup. Formatting/review/whitespace
checks passed; the camera change's cross-platform CI result remains pending.

Transport coverage now queues distinct requests on all four workers before owner
dispatch, verifies response ownership and checks recovery after one handler
throws. The earlier one-off transport crash remains unresolved; this is coverage
work, not a claimed fix. Local Debug and Release configure/build and all 71 tests
passed. Formatting, complete diff review and whitespace checks passed.

The 6d6415e Linux job's retained timeout output shows the executable's directly
linked libraries resolved, Vulkan loader 1.3 queried successfully, and no entry into game main
after starting xvfb-run. Its launcher was PID 1, which prevents Xvfb's parent
readiness signal. The ecf6854 runner uses Docker --init, rejects accidental PID 1
and retains display errors. Both local 71-test suites passed before that commit;
the clean-container check and full Linux graphics job passed for ecf6854. The
exported game completed in seven seconds and the Linux QA archive was retained.

The macOS graphics job for 764e2b4 passed renderer readback, SSAO, editor smoke,
gizmos, window input, live controls and exported-game presentation through
MoltenVK on Apple's Paravirtual device. Its checked archive was uploaded with
seven-day retention. This establishes the exercised hosted virtual-GPU paths,
not a physical-device compatibility survey or signed release.

## Clean-runtime timeout diagnostics — 2026-12-09

The first clean Ubuntu image built successfully, including its no-build-tools
check, but the graphical run exceeded the 90-second subprocess deadline. The
existing helper discarded partial output, so no startup phase can yet be named.
The failure is not described as missing hardware or a successful deployment.

Smoke mode now flushes window/context/asset/first-tick/frame progress. Container
startup reports dependencies, UID and loader API version. Timeout errors retain
partial stdout/stderr; a focused child-process check confirmed both streams are
included. Each container has a unique owned name and is removed in finally,
including timeout paths. The deadline remains unchanged pending diagnosis.

Windows Debug and Release configure/build and all 71 tests pass after the
diagnostic changes. Review and whitespace checks pass. A new Linux CI run is
needed to locate and resolve the clean-runtime stall; macOS GPU checks and
retained artifact results remain pending.

## Platform validation archives and macOS GPU checks — 2026-12-09

Review adds retained macOS/Linux validation ZIPs using MIT-licensed
actions/upload-artifact v7.0.2 at immutable commit
cf430e030ddbb5b0abf93d22962f4752f3646cd9. Names identify architecture, Debug
configuration and source commit; retention is seven days. macOS upload follows
loader/package verification, before new actual GPU checks, so an archive is
available for manual validation if hosted hardware proves unsuitable. Linux
upload follows the clean-container check. No production release is published.

New macOS steps exercise readback, scene rendering, SSAO, editor smoke, gizmos,
window input, live controls and exported-game presentation. Their outcome and
artifact creation remain pending; loader checks alone do not prove these work.
This workflow/documentation-only increment uses the preceding passing local
71-test Debug/Release suites. Review and whitespace checks pass.

Observed CI confirms the macOS loader/export job for 87541a6 succeeded, and
16f80ee's Linux address/undefined sanitizer job passed all 55 headless tests with
transport included. The earlier transport crash remains unresolved. The overall
87541a6 run had an unexecuted/cancelled macOS Release job; it is not reported as
an all-platform CI pass.

## Clean Ubuntu runtime check configuration — 2026-12-09

Windows Debug and Release configure/build and all 71 CTest entries pass.
The existing native export smoke remains unchanged by default. An explicit Linux
container mode now runs the extracted validation game with no network, read-only
game/root files, an unprivileged UID and temporary writable storage. The image
uses a verified immutable official Ubuntu 24.04 digest, OS runtime packages,
Mesa software Vulkan, Khronos validation and Xvfb; its build rejects compiler,
CMake or Python commands being present.

Review checked the image boundary, argument forwarding, working-directory
independence, software-driver selection, source permissions and cleanup.
Whitespace checks pass. Docker is unavailable locally and was not installed;
the actual image build and clean-runtime result remain pending in Linux CI.
macOS native-loader/package and expanded transport sanitizer results also remain
pending. This configuration is not a claim of hardware or clean-machine success.

## Headless transport sanitizer coverage — 2026-12-09

Windows headless Debug configure/build and all 55 CTest entries pass, including
Editor.AgentTransport. Restored graphics-enabled Debug and Release builds and
all 71 tests also pass. The HTTP dependency and transport test target now build
when testing is enabled independently of graphics; both the adapter and pinned
HTTP implementation inherit the existing sanitizer flags. The shipping runtime
still links neither transport nor editor dependencies.

A fresh lifetime/state review found no demonstrated defect explaining the
earlier one-off Windows crash. It remains unresolved; this change expands
coverage rather than claiming a fix. Review checked target/dependency isolation,
unchanged request behavior and instrumentation propagation. Whitespace checks
pass. Expanded Linux sanitizer results and the preceding macOS loader/package
checks remain pending in CI.

## Pinned macOS Vulkan runtime bundling — 2026-12-09

Windows LLVM-MinGW Debug and Release configure/build and all 71 CTest entries
pass. Final expanded native-library archive cases also pass targeted reruns in
both configurations. Checks cover SDK/native hash binding, missing or malformed
native manifests, path/count/case collisions, changed library bytes and archive
corruption even when the ordinary file hash record is updated. Installed-runtime
checks accept only the declared binary/native-library set.

Both local runtime configurations report Vulkan loader 1.4 through --loader-test;
mixed flags are rejected. This creates no window, device or audio output.
The official MoltenVK 1.4.2 public-API macOS archive and universal dylib hashes
were verified locally. Reusing the pinned cache and repairing a deliberately
corrupted extracted member also passed without another download. A hard-link
setup attempt was denied by Windows; the check used a regular workspace copy.

Review covered library/GLFW entry-point lifetimes, adjacent native lookup,
private dependency boundaries, bounded regular-member extraction, immutable pins,
retained licenses, SDK copy/verification, incremental copy targets and explicit
separation between loader checks and GPU validation. Formatting and whitespace
checks pass. No binaries or tool caches are committed.

The preceding b684fb8 CI passed all ten jobs: Windows/Linux/macOS CPU builds,
Linux sanitizers, graphics builds, Windows MSVC import/export checks and Linux
strict Vulkan validation-game export startup. This increment adds macOS build
and exported-loader checks; those results remain pending. Actual macOS GPU
execution, signing/notarization and clean-machine deployment remain unverified.

## Consistent MSVC runtime selection — 2026-12-09

Windows LLVM-MinGW Debug and Release configure/build and all 71 CTest entries
pass. Expanded archive tests reject missing/false MSVC static-runtime metadata
and accept matching static MSVC/MinGW SDK fixtures. The final positive cases also
passed an additional Debug archive-test rerun. Local PE inspection of the actual
MinGW runtime lists Windows/UCRT system imports and no compiler-runtime DLLs.

MSVC targets now select a consistent static CRT before creating dependencies,
with matching Jolt/GLFW policies and an explicit dynamic development option.
SDK metadata records the selection. Windows graphics CI adds dumpbin import
inspection and SDK export/verification. Those MSVC checks are pending; no local
MSVC build or clean-machine claim is made. Review covered CMake policy/target
initialization, dependency ABI consistency, SDK compatibility and CI error
propagation. Whitespace checks pass.

## Integrated engine validation game — 2026-12-09

Windows Debug and Release configure/build and all 71 CTest entries pass.
EngineValidation contains all eleven current serialized component types. Its Lua
script exercises every registered gameplay function and entity equality; review
compared the 63 registration names against its call sites (62 named functions
plus __eq). Assertions run with actual scene assets, prefab spawning, physics,
offline audio and input. The headless shared-model check completes eight ticks
and preserves the authoring document/revision. Both configurations also render
the authored game and export/extract/launch it from an unrelated directory.

The Windows export wrapper created and verified
build/exports/EngineValidation-Windows.zip with 31 hashed files. No binary/archive
is committed. Review checked fixture provenance, complete asset recipes, temporary
entity/voice cleanup, isolated editor playback, scripting coverage and generated
project reproducibility. Formatting and whitespace checks pass.

Export commit `86b0cce` has nine successful CI jobs, including Linux strict Vulkan
export startup and sanitizers. Its macOS Release job was cancelled; the log
endpoint returned unavailable, so no cancellation cause is asserted. Subsequent
CI remains queued/pending. macOS GPU execution, native dependency bundling and
clean-machine deployment remain unverified.

## Export permission validation — 2026-12-09

Windows Debug and Release configure/build and all 69 CTest entries pass.
Archive verification now rejects special Unix permission bits on every entry,
requires ordinary manifest permissions and checks full recorded permission modes.
Regression archives modify both the runtime and manifest with setuid, setgid,
sticky and world-writable modes. All are rejected; the previously generated
Input game archive still verifies. The final expanded archive test also passed
an additional Debug rerun. Review and whitespace checks pass; hosted CI remains
pending. This checks archive metadata, not signing or native deployment.

## Lua and native physics body authoring — 2026-12-09

Windows Debug and Release configure/build and all 69 CTest entries pass.
New behavioral checks exercise scripted box/sphere/capsule creation, property
changes, ray queries and solver synchronization, body removal with retained
Transform, absent reads, invalid motion/types/numbers/dimensions and signed
nonuniform-scale rejection. Native adapter tests reject foreign handles,
restore all tentative components after a global preflight failure and enforce
the 4096-body limit without leaving partial state. The validation scene exercises
the typed body/collider accessors.

Review covered the coupled component edit, nonthrowing rollback, retained
component/entity identities, Lua allocation lifetimes, callback-only mutation
and separation between authoring and backend synchronization. Formatting and
whitespace checks pass. Existing GPU/runtime/export/editor checks also pass;
cross-platform CI remains pending in the hosted queue. Native dependency
bundling and complete platform deployment validation remain unfinished.

## Lua script and audio component authoring — 2026-12-09

Windows Debug and Release configure/build and all 68 CTest entries pass.
The new suite verifies running-script replacement and removal with exactly-once
OnDestroy cleanup, replacement OnCreate timing, unchanged handles, same-asset
assignment, malformed references/types, and rollback when adding a 257th script
or audio reference. Real offline AudioWorld mixing confirms autoplay, volume
changes and voice release after source removal. No audio device is opened.
The validation scene exercises both component accessors.

Review covered copied getter values across Lua allocation/GC, nonthrowing
rollback, bounded reference counts, callback-only writes and the existing
script/audio synchronization boundaries. Formatting and whitespace checks pass.
Cross-platform CI for `86b0cce` and `cdbe36d` was still queued when checked;
this increment's CI is also pending. Body-definition editing and native platform
deployment work remain unfinished.

## Lua render component control — 2026-12-09

Windows Debug and Release configure/build and all 67 CTest entries pass.
The new headless suite covers camera, mesh, environment, directional light and
render settings accessors: absent reads, add/update/remove, numeric/type/path
errors, scene-wide limits, rejected-write preservation, callback-only mutation
and stale handles. The validation scene also exercises these APIs with actual
components. Existing per-operation rollback leaves entity identities intact;
earlier successful callback operations are not rolled back on a later error.

After extending the GPU scene-renderer check, its Debug and Release reruns pass:
Lua changes environment brightness and directional light intensity, and readback
pixels match the expected radiance changes. Local NVRHI validation reports no
errors. Khronos validation and Unix sanitizers require CI; results for this
increment remain pending. Review covered Lua allocation/finalizer lifetimes,
nonthrowing rollback, component ownership, shared limits, naming and formatting.
Script/audio/body-definition editing and complete platform deployment remain
unfinished.

## Packaged game startup and ZIP export — 2026-12-09

The preceding export-plan commit `722146d` passed all ten CI jobs, including
Windows/Linux/macOS CPU builds, Linux sanitizers, and graphics builds on all
three platforms. The Linux graphics job also passed strict Vulkan runtime checks.
The earlier `97a53ae` run had two cancelled macOS jobs; its other jobs passed.

Windows LLVM-MinGW Debug and Release pass 66/66 CTest entries. Metadata tests
cover native executable lookup after working-directory changes, nested scenes,
strict schema/name/version/size validation and missing files. Unix CI additionally
checks content-directory symlink escapes. Archive tests exercise source
preservation, no-overwrite publication, same-size asset corruption, normalized
Unicode filename collisions, omitted transitive glTF buffers, structured CLI
errors, and mismatched/unsupported SDK metadata.

Both GPU export smokes install an SDK, create and verify an archive, extract it
to a Unicode directory and start the actual game from an unrelated working
directory without --scene. Eight frames/ticks and one Lua instance complete with
offline audio. SDK metadata binds the installed binary SHA-256 to its supported
game format. The Windows Export.ps1 wrapper also produced and verified
build/exports/AsterInput-Windows.zip using CMake's full Python interpreter.
The debugger's bundled Python lacks zlib and is not used by the wrapper.

Review covered runtime/editor separation, native path bounds, root-confined
metadata, source-copy stability, regular ZIP entries, Unicode collision handling,
streamed hashes, executable modes, SDK compatibility, exclusive publication and
reserved-directory cleanup. Formatting and whitespace checks pass. No binaries
or generated archives are committed. Cross-platform CI for this increment is
pending; macOS GPU/dependency bundling, signing and clean-machine deployment
remain unverified. The earlier unreproduced transport crash remains recorded.

## Validated export asset plans — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 63/63 CTest entries. New headless
tests cover explicit file/scene plans, actual glTF/audio decoding, bounded script
reads without execution, read-only document/revision/history preservation, invalid
recipe shapes/paths/case collisions, absent direct dependencies, invalid secondary
scenes, external start-scene changes, unsaved edits, active gestures and nested
start scenes using the project asset root. The Input example's real CLI plan
includes five files and 1775148 bytes, including asset provenance.

Review covered root-confined resolution, sorted/deduplicated file ownership,
count/size bounds, decoded resource lifetimes, shared document validation and
CLI errors. Formatting and whitespace checks pass. No packaging or Lua execution
is performed; transitive inclusion/copy stability still needs staged-package
validation. CI for this increment remains pending. Existing GPU, installed
runtime, play-mode and agent checks pass locally.

## Runtime-only installation — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 62/62 CTest entries. A new GPU smoke
installs only AsterRuntime and dependency notices, checks that no editor executable
was installed, and runs from the installation directory with PATH restricted to
System32. Both configurations present eight frames and run the input scene.
Release PE import inspection confirms libc++.dll/libunwind.dll are no longer
required. Retained LLVM/MinGW runtime notices match the verified tool distribution
byte-for-byte. Formatting and whitespace checks pass. Asset packaging and complete
game export remain unfinished; other-platform deployment is unverified.

An earlier Release run reported one AgentTransport segfault without diagnostics.
It has not reproduced: 20 immediate reruns, another 100 reruns with stage markers,
25 debugger runs and subsequent full Debug/Release suites passed. Stage markers
are retained to locate a recurrence. The cause remains unresolved; these reruns
are not evidence of a fix.

CI for 44d95a2 passed all ten jobs: Windows/Linux/macOS Debug and Release CPU
tests, Linux sanitizers and all graphics builds. Linux strict Vulkan, editor,
input and gizmo checks passed, confirming the earlier missing-OpenGL-header fix.
CI for this installation increment is pending. macOS GPU execution is unverified.

## Isolated editor play controls — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 61/61 CTest entries. Headless session
tests cover independent scene/entity identities, preserved authoring revision and
history, start failure, invalid transitions, fixed-step catch-up, pause debt reset,
single steps, shared input, physics movement, offline audio, script faults and
cleanup after OnDestroy failure. Control revisions stay stable during automatic
ticks/no-op controls and change on pause, step and fault.

The live editor agent starts, pauses, steps, inspects, resumes and stops the same
session used by the GUI. It verifies busy rejection of authoring/save/close during
play, unchanged authoring data, and rejection of a replayed single-step request
without another tick. Existing renderer/gizmo/runtime GPU checks pass on the
GTX 1660 SUPER with NVRHI validation. Formatting and whitespace checks pass.

Review covered clone ownership, input lifetime/viewport routing, adapter teardown,
fault inspection, callback cleanup, authoring gates and dual revision checks.
Editor audio is offline; no additional device check was run. Manual play-toolbar
ergonomics and cross-platform play integration remain unverified. Linux/macOS
sanitizer and graphics CI for this increment remain pending; local Khronos layers
are unavailable.

## Linux callback-test include fix — 2026-12-09

CI for 57044b0 passed Windows/Linux/macOS Debug and Release CPU jobs, Linux
sanitizers, and Windows/macOS graphics builds. The Linux graphics build failed
because WindowInputTests included GLFW's default OpenGL header despite using no
OpenGL API. It now defines GLFW_INCLUDE_NONE. The adjusted test rebuilds and
passes in local Debug and Release; formatting and whitespace checks pass.
Linux graphics compilation and strict Vulkan checks remain pending a CI rerun.

## Camera and basic component authoring — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 60/60 CTest entries. Document tests
cover camera add/remove/history, invalid FOV/near/far rollback with unchanged
revision, tag removal, transform add/remove and undo. The real editor agent
adds a camera, undoes/redoes and saves it, and verifies that invalid camera
parameters or removing a physics body's required transform preserve revision.
Existing GPU gizmo, renderer and runtime checks pass. Formatting and whitespace
checks pass. Review confirmed draft reset on selection/source changes, bounded
component fields, shared document validation and history. Cross-platform CI and
manual camera-inspector interaction remain unverified for this increment.

## Physics segment ray queries — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 60/60 CTest entries. Ray tests cover
closest-hit fraction/position/normal, bounded segments and misses, interior hits,
sensors, static/dynamic bodies, sphere/capsule/rotated mirrored box shapes, scene
pose edits/deletion, invalid ray rejection, invalid collider repair, Lua return
values and missing-world/invalid-query errors. The validation scene also queries
its actual physics object through Lua. Formatting and whitespace checks pass.

Review covered query synchronization, body-lock lifetime, opaque hit handles,
finite bounds, interior-normal convention and protected Lua result allocation.
No graphics behavior or dependency changed. Existing local GPU/runtime/editor
checks passed; Linux/macOS and sanitizer CI for this increment remain pending.

## Rotation and scale gizmos — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 60/60 CTest entries. The real GPU
gesture test now drags rotation and uniform scale handles on an object with
mirrored nonuniform scale. It checks that unrelated transform fields and scale
signs survive, each gesture contributes one undo entry, undo/redo restores exact
snapshots, Escape cancels edits while preserving redo, and mode changes during
a gesture are rejected. Existing translation, renderer and live editor checks
also pass. Formatting and whitespace checks pass.

Review covered signed-scale ownership, quaternion extraction from rigid matrices,
transaction lifetime, and shared document validation. Only the edited transform
field is patched. Local tests render ImGuizmo using the GTX 1660 SUPER; they do
not establish manual handle ergonomics or other-platform rendering. Khronos
layers remain unavailable locally. CI for input commit 6237e31 was queued when
checked; CI for these gizmo changes is pending.

## Gameplay input — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 60/60 CTest entries, including
headless input transitions/focus/bounds, shared Lua snapshots across catch-up
ticks, installed GLFW callbacks, and the input runtime scene. Formatting and
whitespace checks pass. Review covered callback ownership, Release validation,
input lifetimes, focus loss, and consuming edges after all scripts in a tick.

In the interactive Release demo, automated Space, left click and scrolling
visibly moved/reset the sphere. Automated arrow presses did not visibly move it;
the user confirmed that a physical Right Arrow moves it right. The cause of the
automation difference is unverified. The demo was stopped through its command
session before the final Release rebuild; its interactive shutdown was therefore
not a clean-exit check. Runtime smoke tests cover normal shutdown separately.
Local GPU checks used the GTX 1660 SUPER with NVRHI validation; local Khronos
layers remain unavailable. Input CI and other-platform interactive checks are
pending. Earlier commits b7a71ba and 4b4536f passed all observed CI jobs.

## Authorized default-device audio check — 2026-12-09

After explicit user approval, Release AsterRuntime ran the audio scene with the
real default device, presented/resized eight frames, ran eight simulation ticks
and one Lua instance, and exited successfully without Vulkan/NVRHI errors. The
user confirmed hearing the brief tone. This validates local audible playback and
shutdown on this Windows workstation; other devices/platforms remain unverified.
The earlier automatic-review block was resolved by the user's explicit approval.

## Scene audio, Lua controls and silent runtime — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 57/57 CTest entries. Scene audio tests
cover lazy creation, paused startup, cache sharing, volume updates, play/pause/
resume/stop, identity replacement, invalid input repair, strict schema/count limits
and Lua commands. Invalid Lua audio-source placement rolls back the added transform.
Prefab comparisons preserve AudioSource fields. The live editor agent authors,
undoes/redoes and saves the component. The silent runtime example produces nonzero
PCM while exercising Lua controls, presentation, resize and clean shutdown.

Review covered cache/voice ownership, device-thread isolation, initial auto-play
suppression for explicit controls, preflight/fault behavior, camera listener
selection, component copy coverage and guarded Lua calls. Formatting and whitespace
checks pass. The audio foundation `d540bc9` passed every Linux/macOS job, including
sanitizers and strict Linux Vulkan checks. MSVC rejected an integer zero passed
through std::fill to a float buffer; the fills now use explicit float values.
Replacement CI results remain pending.

Automatic approval review rejected the real default-device tone check, interpreting
the user's hardware-validation condition as requiring manual intervention. User
permission was requested; no real-device tone was run. Speaker validation remains
pending, and offline passes do not establish audible output. Input, general
component editing, editor play controls and packaged export remain unfinished.

## miniaudio clip and mixer foundation — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 55/55 CTest entries, including all
existing GPU/live-editor checks. Device-free audio tests verify owned PCM copies,
stereo WAV decoding, mono-to-stereo 24-to-48-kHz conversion, sample amplitude,
looping across clip boundaries, pause/resume, gain, silence after stopping,
one-shot reclamation, spatial panning, listener validation, voice limits and
stale/foreign handle rejection. The core validation scene mixes a short clip;
its check permits the backend's observed initial zero sample and verifies the
following rendered signal. No speaker output was used to establish these results.

Review covered immutable PCM lifetime, stable sound/data-source addresses,
exception cleanup, non-copyable backend owners, arithmetic/work bounds, private
dependency definitions, license identity and fixture provenance. Formatting and
whitespace checks pass. Scene/Lua audio integration and hardware validation remain
pending. The preceding prefab CI passed Linux/macOS CPU builds and sanitizers;
MSVC accepted the Lua dispatch correction but rejected an int-to-float argument
in the new prefab test. That fixture now supplies an explicit float. Replacement
CI, including miniaudio platform compilation, remains pending.

## Prefab spawning and MSVC dispatch correction — 2026-12-09

Windows LLVM-MinGW Debug and Release pass 54/54 CTest entries. Tests compare all
supported component values, fresh UUIDs, existing reference stability, placement,
absent tags/transforms, combined-scene conflicts, size bounds and self-instantiation.
Lua tests verify returned handles and next-tick script startup. The GPU runtime
loads one sphere prefab three times, simulates/presents/resizes, and completes
with four script instances. The core validation scene also instantiates a prefab.

Review checked rollback of partially constructed entities, preflight global
constraints, explicit copy coverage, path confinement, Lua allocation ordering,
UUID collisions and runtime ownership. Formatting and whitespace checks pass.
Lua commit `77aad97` passed Linux/macOS CPU builds and Linux sanitizers; MSVC
rejected unreachable template branches under the existing warnings-as-errors
policy. Those branches now use mutually exclusive compile-time paths, without
disabling warnings. Its replacement CI result remains pending. Audio, general
component editing, input, editor play controls and export remain unfinished.

## Lua lifecycle and physics scripting — 2026-12-09

Windows Debug and Release pass 52/52 CTest entries, including GPU presentation
and resize of three independent scripted rigid bodies and live editor agent
script-reference edits/history/save. Headless tests cover the exposed entity,
transform and physics methods, isolated module state, equality, stale access,
creation/destruction, skipped deleted snapshot entries, shutdown errors,
text-path confinement, source/instance limits and memory/instruction exhaustion.
The validation scene now runs a Lua callback before its physics tick.

Review checked C++ exception linkage, protected allocating Lua operations, allocator
accounting/lifetimes, callback invalidation, VM teardown, bounded work, serialization
and runtime/editor dependency separation. Formatting and whitespace checks pass.
The Jolt integration at `a85033c` passed every CI job, including Windows/macOS/Linux
CPU builds, graphics compilation, Linux sanitizers and strict Vulkan validation.
Lua CI results are pending for this increment. Local Khronos layers and macOS GPU
runtime remain unavailable. Prefabs, general component editing, input, audio,
editor play controls and packaged export remain unfinished.

## Rigid bodies and fixed-step runtime — 2026-12-09

Windows Debug and Release builds pass all 50 CTest entries on the GTX 1660 SUPER.
Tests cover real Jolt contact settling, impulses and mass, thin-floor CCD,
sensors, capsules, minimum-radius spheres, kinematic targets, multiple worlds,
stale/foreign handles, invalid-input recovery and all collider/motion codecs.
Strict persistence checks reject malformed physics fields, orphan components,
invalid scale/position and excessive body counts. Clock tests cover fragmented
time, bounded catch-up, invalid elapsed time and retry after callback failure.
The live editor agent authors both physics components, undoes/redoes and saves
them. The runtime physics scene presents and resizes through the shared renderer.

Review covered backend ownership/registration, exception cleanup, preflight
validation, bounded work, stale entity identity, dependency isolation, license
identity and formatting. Local Khronos layers remain unavailable; NVRHI validation
is enabled. Physics CI and Linux sanitizer results are pending for this commit.
The preceding SSAO (`cfa6053`) and render-settings (`0d3fad1`) workflows both
completed successfully, including strict Linux Vulkan checks and sanitizers.
Lua gameplay, audio, editor play mode and packaged export remain unfinished.

## HDR sky background — 2026-12-08

Windows Debug and Release pass 42/42 CTest entries. GPU sky readback checks use
asymmetric HDR bands to verify north/south orientation, camera turning/translation, environment
rotation, intensity scaling and zero intensity. Values above 1 remain HDR. D32
readback confirms the sky preserves cleared depth; singular cameras and image
feedback loops fail before rendering. The live editor scene test exercises the
shared source-resolution sky upload and environment edits/reload.

The complete CI workflow at header fix `b0bd094` is green, including all MSVC,
macOS/Linux builds, sanitizers and strict Linux Vulkan/editor checks. Specular
commit `ba4253a` CI is in progress at this checkpoint. Local Khronos validation
layers and macOS GPU runtime remain unavailable; shadows, SSAO, simulation and
export remain unfinished.

## Specular scene environment lighting — 2026-12-08

Windows Debug and Release pass 42/42 CTest entries. GPU checks cover metallic
reflection through all six cube directions, filtered roughness mip selection, opposite environment rotations,
smooth and fully rough BRDF responses, ambient occlusion, environment removal,
unlit materials and source-owner expiry after binding. Existing material/HDR,
CPU asset, gizmo and live editor checks pass. The cube and BRDF table are shared
within the scene viewport and update through the existing environment component.
Synchronous bounded preprocessing and finite RGBA16F uploads are documented.
Sky rendering, shadows, SSAO, simulation and export remain unfinished. MSVC CI
revalidation of header fix `b0bd094` is pending; local Khronos/macOS GPU/Unix
sanitizer limitations remain.

## Specular environment preparation — 2026-12-08

MSVC CI exposed a missing explicit `<string>` include in the environment test;
the environment and prefilter tests now include their standard-library headers
directly. Unix builds/sanitizers/strict GPU checks passed at `c293400`; its three
MSVC jobs failed on that test include. MSVC revalidation of the fix is pending.

Windows Debug and Release pass 42/42 CTest entries. CPU prefilter checks cover
cube faces/edge conventions, constant HDR mip energy, directional blurring,
smooth Fresnel limits, the independent fully rough normal-incidence integral
1-ln(2), LUT ranges, and pre-allocation work limits. Existing GPU, agent and
gizmo regressions continue to pass. Specular GPU integration remains pending.
The default bake on this host measured about 0.8 s for the cube and 0.6 s for
the BRDF table with the Debug core library; these are observations, not latency
guarantees. Local Khronos/macOS GPU/Unix sanitizer limitations remain.

## Diffuse scene environment lighting — 2026-12-08

Windows Debug and Release pass 41/41 CTest entries. New coverage includes the
Environment codec/single-environment invariant, root-confined HDR loading, shared
cache ownership/budgets, invalid assets, GPU diffuse energy, zero intensity,
opposite Y rotations, ambient occlusion and unlit behavior. The live editor agent
test now edits environment intensity/rotation, undoes/redoes and saves them.
The core validation scene includes the new component.

The inspector was exercised in the real editor: intensity 0.25 to 2 visibly
brightened normal and mirrored meshes; one Undo restored the field, lighting and
clean document state. The editor closed cleanly. The sample project includes a
small Aster-authored HDR fixture. Specular IBL and sky rendering are not yet
implemented; local Khronos/macOS GPU/Unix sanitizer limitations remain.

## HDR environment preparation — 2026-12-08

Windows Debug and Release pass 41/41 CTest entries, including the existing GPU,
gizmo and live editor checks. New CPU tests preserve constant radiance/diffuse
energy at 1x1, even and odd resolutions, reproduce exact hemispherical Lambert
response and independent quarter-sphere coefficients, and check cardinal/polar
orientation, seam filtering and invalid values/shapes. This is CPU preparation;
it does not yet establish GPU environment lighting.

The material (`2bab4e9`) and HDR (`b6b3524`) CI runs passed all Windows, Linux,
sanitizer and strict Linux graphics checks. Each workflow had cancelled macOS
jobs and therefore was not fully green. The preceding tangent workflow
(`d4755ea`) completed successfully on all jobs. Local formatting/whitespace
checks pass. macOS GPU runtime and local Unix sanitizer limitations remain.

## HDR scene pass and glTF material maps — 2026-12-08

Windows Debug and Release pass all 40 CTest entries on GTX 1660 SUPER, including
the real editor agent session and gizmo tests. Runtime and editor window/resize
smoke checks both exit cleanly. NVRHI validation reports no errors; local Khronos
layers remain unavailable.

CPU coverage includes MikkTSpace tangent bases, mirrored UV seam splitting,
degenerate UVs, vertex budgets, UV-set selection, authored tangent preservation,
flat-normal tangent replacement and ignored unlit normal maps. GPU checks cover
all five material maps, linear versus sRGB uses of a shared image, metallic and
roughness channels, normal +Y and mirrored bases, zero normal scale, occlusion
strength without darkening direct light, and emissive UV transforms/color space.
The HDR tests read exactly 4.0 from the floating-point scene target, then check the
display result. Independent asymmetric half-float inputs verify exposure at -1,
0 and +1 stops, saturation, negative-input clamping and display orientation.
Invalid exposure values fail before command recording.

The complete CI workflow for tangent commit `d4755ea` passed, including Windows,
macOS and Linux builds, sanitizers and strict Linux Vulkan/editor validation.
Material commit `2bab4e9` CI is queued at this checkpoint. The earlier agent
commit `329285c` passed every job except a cancelled macOS graphics job. macOS
GPU runtime validation still requires MoltenVK; this Windows host cannot run the
Unix sanitizer configuration. IBL, shadows, SSAO, simulation and export remain
unfinished.

## Textured material preview and mip filtering — 2026-12-08

- Windows Debug and Release: 32/32 CTest entries passed in each configuration.

- Windows GPU checks cover uploaded texture color, minified mip selection, lit
  material response, alpha-mask/depth interaction and mirrored winding, with full
  context teardown/recreation. The imported GLB window/resize smoke test passes.
- CPU checks verify sRGB versus linear averaging, odd-size area coverage, constant
  image preservation, invalid mip source shape and sampler validation.
- Review checked std140/push-constant layout, distinct register/descriptor bindings,
  texture/mip budgets, sampler modes, finite shader inputs, culling, alpha behavior,
  GGX lighting bounds and unsupported blended transparency reporting.
- Strict Linux GPU CI caught NVRHI's required Vulkan 1.3 synchronization2 path.
  Aster now requests Vulkan 1.3, checks synchronization2/timeline support and enables
  both features at device creation. This replaces the insufficient 1.2 assumption;
  local hardware success alone did not establish correct Vulkan feature use.

## Mesh preview and shader pipeline — 2026-12-08

- Windows Debug and Release: 32/32 CTest entries passed. GPU verification covers indexed triangle color/coverage and depth
  occlusion, in addition to odd-width clear/readback and context recreation.
  Tests also reject a second simultaneous Vulkan context.
- Imported GLB windowed smoke test passed on GTX 1660 SUPER, including resize.
- GLSL-to-SPIR-V builds use pinned glslang 16.7.0 source; generated shader headers
  stay in the build directory. Source changes rebuild the embedded shaders.
- Review checked vertex layout and push-constant alignment, upload completion,
  per-format/depth pipeline compatibility, framebuffer/depth teardown, invalid
  model rejection, and cached per-primitive bounds for instanced previews.
- Linux CI now links the runtime successfully. Its next failure was an outdated
  hard-coded Mesa ICD filename; CI now discovers the installed manifest. Source
  caches and bounded job concurrency reduce repeated dependency fetches after one
  runner received an upstream HTTP 403. Full validated Linux GPU results remain
  pending until the corrected workflow runs.

## Static assets and image decoding — 2026-12-08

- Windows Debug and Release: 32/32 CTest entries passed, including hardware GPU
  readback. Asset tests pass for embedded glTF, external-resource glTF and GLB,
  verifying geometry, flat normals, UVs, material factors, decoded PNG pixels,
  sampler/image binding and node world transforms.
- Negative tests cover malformed accessor counts/bounds, invalid index data,
  unsupported topology/extensions, missing positions/files, invalid factors,
  node cycles, remote/malformed images and traversal toward a real sibling file.
- PNG and Radiance HDR decode checks verify pixels, format/API mismatch, invalid
  input and dimension limits. HDR comparisons allow one RGBE quantization interval.
- Review checked budgeted parser allocation, RAII file/parser/image cleanup,
  overflow-safe accessor bounds, canonical resource containment, generated-normal
  semantics, persistent mesh-reference validation and licenses. C parser/decoder
  targets also inherit sanitizer instrumentation on the sanitizer preset.
- Linux CI exposed an upstream static-library dependency missing from CMake's
  graph; explicitly linking NVRHI's Vulkan backend to its common library corrects
  one-pass Unix link ordering. Verification is pending the next CI run.

## Agent document model — 2026-12-08

- Windows Debug and Release: 31/31 CTest entries passed with GPU tests enabled.
- Added behavioral coverage for atomic command batches, failed preconditions,
  rollback, UUID selection after scene replacement, undo/redo, redo invalidation,
  no-op preservation, history limits, load failure, and CLI file operations.
- Review checked exception boundaries before document/history mutation, read-only
  access to active scenes, bounded input/history, structured CLI diagnostics, and
  avoiding writes to input files.
- CI confirmed MSVC and macOS graphics compilation after the include fix. Ubuntu
  graphics compilation exposed GLFW's implicit OpenGL-header include; explicitly
  setting both GLFW_INCLUDE_VULKAN and GLFW_INCLUDE_NONE removes that unwanted
  dependency. Local retests passed; the next CI run will verify the Linux fix.

## Persistent scenes — 2026-12-08

- Windows Debug and Release: 26/26 CTest entries passed, including hardware GPU
  readback and the new UUID/persistence behavioral suite.
- UUID tests verify canonical parsing, version/variant bits, 10,000 generated
  identities, duplicate rejection, lookup cleanup, and stale runtime handles
  after restoring a persistent ID.
- Persistence tests verify all delivered components, deterministic round-trips,
  missing tags, invalid schemas/numbers/versions, unknown codecs/fields,
  duplicate keys/UUIDs, size/depth limits, and preserving an active scene after
  load failure. Numeric conversion checks range before narrowing to float.
- Pre-commit review checked identity-map rollback and destruction, format limits,
  duplicate-key handling, error boundaries, unsupported-component data loss,
  dependency pin/license, API lifetime contracts and Release behavior.

Cross-platform feedback on the graphics commit found a missing explicit `<string>`
include in the math test under MSVC; commit `0b9240d` fixes it. The graphics code
compiled on macOS, and Ubuntu CPU/sanitizer tests passed. Required-validation Linux
GPU CI and the remaining platform jobs were still pending when this entry was made.

## Graphics bootstrap and scene math — 2026-12-08

- Windows Debug and Release: 25/25 CTest entries passed in each configuration,
  including GPU pixel readback and context recreation on NVIDIA GeForce GTX 1660 SUPER.
- Automated windowed Debug and Release smoke tests: eight presented frames and
  framebuffer resize passed; NVRHI reported no validation errors.
- Khronos validation layers are unavailable locally. CI now includes Linux Mesa
  software Vulkan readback/presentation with required Khronos validation. Results
  are pending until that workflow has run; macOS runtime remains unverified.
- Transform/camera tests cover composition order, inverse, quaternion normalization,
  Vulkan near/far depth mapping, aspect and Y conventions, and invalid inputs.
- Review checked RAII teardown order, constructor rollback, dispatcher ownership,
  image-state transitions, per-image presentation semaphores, resize/minimize
  deferral, dependency pins/licenses, and CPU/GPU test separation. The first GPU
  test exposed an invalid resting texture state, which was fixed and retested.
  GLFW's Vulkan declarations are explicitly enabled so include sorting is safe.

## Live editor agent control

Windows Debug and Release pass 39 CTest entries each, including command dispatch, loopback
transport and an actual editor process controlled over HTTP. The process test
inspects/selects/edits a mesh, rejects a stale write and unsaved close, undoes and
redoes, reframes/reloads assets, saves to a scratch project and closes cleanly.
Transport checks cover authentication, Host/Origin checks, content types,
editor-thread dispatch, cancellation before execution, uncertain in-flight
completion and pending shutdown. Local runs used desktop/loopback permissions;
local Khronos layers remain unavailable. Formatting and whitespace checks passed.
Review covered authentication boundaries, main-thread ownership, queue/body
budgets, deadlines, revision invalidation, protocol errors, client proxy/redirect
handling, project-path discovery and orderly process shutdown.

A transient Windows ReplaceFile sharing failure was reproduced during testing.
Saving now retries only sharing/replace-removal failures, revalidating the external
file precondition each time. Ten additional project persistence runs passed.
Project manifests must be regular files; Unix CI includes a FIFO rejection check.

CI at `98fbfb2` passed the complete workflow. At `749fb8e`, all jobs passed except
a cancelled macOS Debug CPU job; that workflow was not green. Live-agent CI is
pending and includes transport tests on all platforms plus a Khronos-validated
Linux editor process test.

## Viewport picking

Picking tests cover nearest depth, camera near/far rejection, top-left image
coordinates, triangle misses inside world bounds, mirrored/nonuniform/singular
transforms, front/back/double-sided faces, stable equal-depth selection and invalid
inputs. The Release editor was visually checked by clicking both example meshes
and empty space; hierarchy selection, inspector contents and gizmos followed.
Windows Debug and Release builds passed all 36 CTest entries, including both GPU
tests. Both editor configurations passed the window/resize smoke. Formatting and
whitespace checks passed. A hover regression ensures a hidden gizmo cannot block
later viewport selection; the adapter uses ImGuizmo's current-operation hover
query rather than its previous-frame aggregate.

The complete CI workflow at `7914328` passed, including all platform CPU builds,
sanitizers, graphics compilation and Linux Khronos-validated runtime/editor checks.

## Translation gizmos and grouped history

The Windows editor was visually checked with real X/Y-axis drags, one-step undo,
restored saved-state indicators and a mirrored instance retaining its negative
scale. The GPU-enabled deterministic gesture test additionally drives ImGui input
through drag/release, Escape cancellation while held, release suppression after
cancellation and redo preservation. It verifies rotation and signed scale remain
unchanged and renders each frame through NVRHI without a desktop window.

Document tests cover 80 validated previews collapsing into one undo entry, no-op
gestures, cancellation, failed previews, nested-transaction rejection and blocked
load/undo/redo. Project tests reject open/save during an active gesture.
Windows Debug and Release builds passed all 35 CTest entries, including GPU
readback and deterministic gizmo gestures. Both editor configurations passed the
window/resize smoke. Formatting and whitespace checks passed. Review covered
transaction exception safety, reference invalidation, gesture cancellation,
mirrored/singular transform handling and editor-only dependency isolation.

CI at `31bb670` passed Linux Khronos-validated GPU readback, presentation/resize
and editor smoke, all three graphics builds, sanitizers and all CPU jobs except
a cancelled macOS Debug job. The complete workflow therefore was not green.
Newer viewport/gizmo CI results remain pending.

## Scene viewport and asset ownership

The viewport increment adds CPU checks for immutable shared assets, entity UUID
snapshots, transformed/mirrored bounds, missing files/mesh indices and cache entry
limits. GPU readback covers 32 batched instances with a translated asymmetric
triangle. The asymmetric UI alpha/scissor test also checks vertical orientation.
These checks caught and corrected double Y inversion: NVRHI uses negative Vulkan
viewport height, requiring conversion from Aster's positive-viewport matrices.

The Windows editor was visually inspected through the computer-use skill:
hierarchy selection populated the inspector, an Enter-committed position edit
moved the rendered mesh, and Undo restored its geometry and clean saved state.
The example includes two shared-asset instances, including a mirrored transform.
Windows Debug and Release builds passed all 34 CTest entries, including GPU
readback. Both editor configurations passed the graphics-project smoke with
navigation, frame-all and resize. Formatting and whitespace checks passed.
Review covered immutable asset ownership, failed reloads, cache/draw budgets,
batched constants, viewport resize/texture lifetimes, camera bounds and image
orientation. Cross-platform results remain pending.

## Project sessions

Windows Debug and Release builds and all 33 CTest entries passed on 2026-12-08.
Both editor configurations opened the example project and completed their GPU
pixel/history/resize smoke. New project checks cover load/save round trips,
modified state across undo/redo/save, preserved history, external-write conflicts,
failed-open rollback, manifest bounds/versions/duplicate keys, portable asset
names and temporary-file cleanup. Unix CI additionally exercises symlink escapes.
Review checked file replacement, retained permissions, bounded reads, session
exception safety and unsaved-change prompts. Cross-platform results for this
increment remain pending.

## Standalone editor shell and Vulkan features

Windows Debug and Release builds and all 32 CTest entries passed on 2026-12-08.
The editor smoke additionally verifies GPU pixels for textured alpha blending
and scissor clipping, entity creation/history, presentation and resize. Both
configurations were exercised on the GTX 1660 SUPER. Local Khronos layers are
unavailable; NVRHI validation is enabled.

CI for `cafbdf2` passed Windows/Ubuntu CPU tests, sanitizers and all three graphics
builds; the macOS Release CPU job was still queued when inspected. Linux Khronos
validation exposed missing dynamic-rendering feature enablement, corrected in
this increment. Its rerun is pending; do not infer strict validation success from
local driver acceptance. Interrupted NVRHI recordings now submit their already
recorded work during exception cleanup to release upstream self-references; an
invalid empty model exercises this path before subsequent GPU checks.

Pre-commit review covered editor dependency isolation, resource lifetimes,
transaction/selection invalidation, pipeline attachment compatibility, shader
bindings, clipping and dynamic font-texture updates. Project persistence,
viewport/gizmos and complete component authoring remain pending.

## Initial scene core

Local checks on Windows, 2026-12-08, using LLVM-MinGW/Clang 23.1.7,
CMake 4.5.1, and Ninja 1.13.2:

| Check | Result |
| --- | --- |
| Debug configure and build, warnings as errors | Passed |
| Debug CTest suite | 23/23 passed |
| Release configure and build, warnings as errors | Passed |
| Release CTest suite | 23/23 passed |
| clang-format check | Passed |
| Git whitespace check | Passed |
| Windows tool bootstrap, download hashes and extraction | Passed |
| Linux/macOS and sanitizers | CI configured; results pending |

The behavioral suite covers scene/entity identity, invalid and foreign handles,
component creation/access/removal, duplicate insertion, exception recovery,
const access, move-only ownership, lifetime cleanup, stable component addresses,
ordered snapshots during mutation, and 10,000 create/destroy cycles. The validation
scene covers the currently implemented engine component (`TagComponent`).

Pre-commit review checked ownership and invalidation, release-mode error handling,
exception paths, naming/formatting, test coverage, build flags, tool isolation,
CI configuration, and consistency between documentation and delivered features.
Review adjustments kept warning policies private to Aster targets and aligned
pointer/reference/template formatting and static naming with the project style.

The project skill was reviewed for valid name/description frontmatter, scope,
working references, and complete instructions. The bundled Python skill validator
could not execute because the host Python lacks PyYAML; this is separate from
the successfully executed C++ build and tests.

These checks establish the local foundation only. They do not validate an editor,
GPU rendering, scripting, audio, physics, or game export, which are not implemented.

## BlockForge Milestone 01 — 2026-12-14

### Debug validation

`./tools/Build.ps1 -GpuTests` configured/built Debug and passed **119/119**
CTest entries (220.26 seconds), including 28 GPU-labelled and five GUI-labelled
checks. `Integration.BlockForgeGame`, `Runtime.BlockForgeGame` and
`Runtime.ExportedBlockForge` passed. Existing BlockFall integration, runtime and
export checks also passed. The initial added ceiling-rotation regression failed;
the geometry-dependent kick fix is included in this successful full rerun.
The final strengthened invalid-developer-tag test was rebuilt and separately
rerun successfully in both configurations (Debug 4.22 seconds).
Local full-run log: `build/blockforge-debug-gpu-final.log`.

### Release validation

`./tools/Build.ps1 -Preset release -GpuTests` configured/built Release and passed
**119/119** entries (130.45 seconds), including the same GPU/GUI groups. A final
three-test BlockForge-only run passed integration, real Vulkan startup and exported
startup (7.75 seconds); the strengthened invalid-tag integration test subsequently
passed again (1.12 seconds). Earlier non-GPU Release runs also passed 90/90
during development. Local full-run log: `build/blockforge-release-gpu-final.log`.

### Export and developer tooling

The real export smoke test created/verified the archive, extracted it, and ran its
runtime from an unrelated directory without a scene argument. This exercises the
actual generated Lua bundle and its own glTF assets. A copy is available locally
as `build/BlockForge-M01.zip`, extracted under `build/BlockForge-M01/`.
`py tools/ExportGame.py verify build/BlockForge-M01.zip` returned ok with 32 payload
files. The copied executable separately presented eight frames, updated one script
instance and exited successfully. Builds/packages are intentionally uncommitted.
The Windows archive's executable is `AsterRuntime.exe` at its root.

The generator's empty/rows/cavity/nearly-full presets were exercised in a disposable
workspace-local directory, with 0/16/38/171 seeded cells respectively. Public-mode
generation disabled developer overrides and omitted initial cells. The development
scene and bundle remain the default empty-board version. The integration test checks
bundle/source consistency, validates imported geometry and export preflight, drives
real input/fabrication/processing/restart and preserves the authoring document.
Pure geometry/simulation assertions use those same bundled source functions.

### Review and remaining acceptance

The full added/modified diff was reviewed for gameplay correctness, ownership,
validation, naming, test coverage and milestone scope. `git diff --check` and staged
diff whitespace checks passed after removing trailing blank lines. No engine code,
new dependency, BlockFall file or branding asset changed (the shared asset README
only gained BlockForge provenance). No CI result for this new branch is claimed.

These are Windows automated/headless and real Vulkan startup/export results, not a
human visual/usability playtest. Manual repeated-cycle playtesting, narrow viewport
readability and physical controls remain for the user. Fabrication currently uses
the documented keyboard fallback because Lua lacks viewport-to-scene conversion;
mouse fabrication is not implemented. Linux/macOS native or sanitizer runs were
not performed on this Windows host. No broader distribution acceptance is claimed.

## BlockForge Milestone 01B — 2026-12-14

### Debug validation

`./tools/Build.ps1 -GpuTests` configured/built and passed **119/119** entries in
237.22 seconds (`build/blockforge-01b-debug-accepted.log`), including all 28
GPU-labelled and five GUI-labelled checks. This includes real BlockForge and
BlockFall gameplay, runtime and exported startup, the new projection-scale
invariance cases, shared input snapshots and editor focus/occlusion checks.

### Release validation

`./tools/Build.ps1 -Preset release -GpuTests` configured/built and passed
**119/119** entries in 143.23 seconds (`build/blockforge-01b-release-accepted.log`).
The earlier non-GPU Debug run passed 90/90. Final suites include the strengthened
keyboard/mouse cursor handoff, all twelve collection slots, edit/refund/color
assertions and actual GPU projection/readback-to-ray correspondence. These are
observed local Windows results; no CI or non-Windows result is inferred.

### Behavior coverage

Tests cover offset and half-open viewport bounds, logical DPI/resize scaling,
rotated cameras, homogeneous projection scaling, singular/nonfinite inputs,
strong mapping replacement guarantees, focus/occlusion suppression, and press-edge
positions independent of subsequent cursor motion. Real ImGui overlapping-window
checks exercise routing; a GPU triangle projection/readback test confirms the ray
corresponds to the rendered top-left-origin pixel location. Playback uses the
owned authored-camera snapshot and preserves the authoring-camera choice.

The actual bundled BlockForge code is checked against all six source modules.
PlaySession mouse input drives placement/removal, colors, enabled/disabled buttons,
direct selection, editing/save/cancel, invalid edits/clicks, Processing restrictions,
and keyboard navigation while the pointer rests on another cell. Pure assertions
call those same game functions for cost deltas, reserve guarantees, refund integrity,
ID/order preservation, metadata ownership, all twelve tiles, deterministic delivery,
color-preserving rotation/settling/row compaction, pause and restart. The authoring
document remains unchanged. Existing engine and BlockFall checks remain intact.

### Graphical and standalone checks

Windows native computer-use inspection reproduced fragmented old geometric letters
in the existing editor session. The new Vulkan standalone view was inspected at a
1280 by 720 content size: joined letter strokes were solid/readable, enabled buttons
were distinct, and mouse construction, palette choice, collection preview, edit,
draft-only recoloring and Save were exercised. The original colored preview stayed
unchanged during editing; Save updated it with the same ID and material balance.

Embedded editor Play was inspected with ordinary docked and larger viewport layouts.
The activation click was consumed, the next click placed the targeted cell, and
right-click removed it without camera orbit. These placement/removal checks were
repeated against the final Release editor, including the post-NewFrame routing
path. The final UI keeps the full default layout in the visible game image; very
small docked views still need enlargement for comfortable text/preview size.
The last Release inspection used --no-layout and stopped play without authoring edits.

The final Release export smoke test created/verified/extracted a real archive and
started it from an unrelated directory. A copy is available locally as
`build/BlockForge-M01B.zip`, extracted under `build/BlockForge-M01B/`.
`py tools/ExportGame.py verify build/BlockForge-M01B.zip` returned ok with 32 payload
files. The copied executable separately presented eight frames, ran eight fixed
steps and updated one script instance successfully. Packages/builds are uncommitted.

### Review and limitations

The entire diff was reviewed for API safety, ownership, naming, source/bundle
consistency, edit atomicity, economy invariants, input focus/routing and milestone
scope. Both working and staged git diff --check passed. No dependency, font license,
BlockFall source/asset or branding change was introduced. The geometric font remains
an interim uppercase/digit solution, without anti-aliasing, shaping or hinting;
its prior per-pixel gutters were removed rather than merely scaled up.

Dragging/painting, mouse Processing controls and the explicitly deferred gameplay
systems remain unimplemented. Physical multi-monitor DPI changes, accessibility,
color-vision differentiation and extended player usability are for subsequent
manual playtesting; automated DPI math does not establish all hardware behavior.
Linux/macOS native and sanitizer execution were not performed on this Windows host.
The manual acceptance checklist is in BlockForge.md. Stop here for user feedback
before expanding gameplay.

## BlockForge Milestone 01C — 2026-12-15

### Debug validation

`./tools/Build.ps1 -GpuTests` configured/built and passed **119/119** entries in
226.72 seconds (`build/blockforge-01c-debug.log`). All existing BlockFall integration,
runtime/export, engine GPU and GUI checks passed. After the final controls spacing
and scrap-label adjustments, all three BlockForge checks passed again in 21.08
seconds (`build/blockforge-01c-debug-focused-final.log`).

### Release validation

`./tools/Build.ps1 -Preset release -GpuTests` configured/built and passed
**119/119** entries in 136.14 seconds (`build/blockforge-01c-release.log`). The final
three-test BlockForge-only run passed in 9.65 seconds
(`build/blockforge-01c-release-focused-final.log`). Both full suites included 28 GPU-labelled
and five GUI-labelled entries. These are observed local Windows results, not CI claims.

### Economy and interface coverage

The real simulation tests manufacture/deliver/settle monomino batches on a two-column
board to clear rows over repeated cycles at 60% and 70% recovery. They verify hidden
remainder retention, exact conversion into visible bonus units, cumulative recovered
material, zero carryover independence, no award before the final delivery settles,
zero-clear cycles, pause, deterministic traces, reset on restart, zero/full recovery
and six-decimal rate conversion. Existing cost/edit/refund/color/shuffle/gameplay
assertions continue to pass against the actual bundled source functions.

UI tests check disjoint board/workstation/inventory/footer zones, all twelve tiles
inside the inventory, context-specific controls, paused disabled actions, footer
award contents, hidden-progress/bonus labels and bounded instruction-line width.
The integration test still drives real keyboard and mouse fabrication, selection,
transactional edits, Processing, pause/restart and authoring-document preservation.
Generated bundle/source consistency and real asset/export preflight remain checked.

### Graphical and export observations

Native Windows standalone inspection at a 1280 by 720 content size confirmed distinct
board/workstation/inventory backgrounds, a readable empty-inventory prompt, a visible
randomized-delivery label and separated economy/status lines. Pause displayed an
explicit board overlay and disabled the fabrication actions. A small controls-line
overrun was observed and corrected by tightening separator spacing; the final source
passed bounded-width and runtime/export checks. Processing presentation is exercised
by real gameplay integration, with further player visual/usability acceptance left
for the next playtest. No physical multi-DPI or non-Windows visual result is claimed.

The final Release export was copied to `build/BlockForge-M01C.zip` and extracted under
`build/BlockForge-M01C/`; builds/packages remain uncommitted. Archive verification
returned ok with 32 payload files. The copied executable independently presented
eight Vulkan frames, simulated eight fixed steps and updated one script instance
successfully (`build/blockforge-01c-delivery-smoke.log`).

### Review and remaining limits

The full diff was reviewed for exact accounting, reset/persistence semantics,
phase/input preservation, layout separation, naming, ownership and milestone scope.
Working and staged git diff --check passed. No C++ engine, dependency, BlockFall or
branding change was introduced. Recovery is deliberately quantized to millionths;
only complete material units are spendable. Default ten-cell rows at 60% still yield
exactly six units and no fractional scrap. Whole-unit leftovers retain their existing
carryover behavior rather than being rounded to tetromino-sized production capacity.

The geometric font and very small viewport readability limits remain. Linux/macOS
native/sanitizer runs were not performed on this Windows host. Partial/full queue
control, terminal-style presentation, special cores, external shipments, rotation
limits and upgrades remain future design notes. Stop here for another player pass.

## BlockForge Milestone 02 — 2026-12-15

### Debug validation

`./tools/Build.ps1 -GpuTests` configured/built and passed **119/119** tests in
274.50 seconds (`build/blockforge-02-debug-final.log`). This includes existing
BlockFall, engine, runtime/export and five GUI checks. The final presentation
changes were subsequently checked by all three focused BlockForge tests, passing
in 49.24 seconds (`build/blockforge-02-debug-focused-final.log`).

### Release validation

`./tools/Build.ps1 -Preset release -GpuTests` configured/built and passed
**119/119** tests in 145.83 seconds (`build/blockforge-02-release-final.log`).
After the final presentation corrections and C++ formatting, all three focused
BlockForge checks passed in 14.64 seconds
(`build/blockforge-02-release-focused-final.log`). Both full suites include 28
GPU-labelled tests. These are observed local Windows results, not CI results.

The first direct focused CTest invocation omitted the compiler runtime DLL directory
from PATH and could not launch Integration.BlockForgeGame (0xc0000135). Repeating
with the same toolchain PATH used by Build.ps1 resolved that launch environment error.

### Behavioral and reference coverage

Tests exercise malformed definitions, exact/missing/unwanted occupancy, waste identity
through compaction, whole-batch completion, zero-material success before funding
failure, blocked-spawn and funding failure, one-time issuance/settlement/rewards,
ordinary-job loss settlement, joint whole/fractional anti-farming caps, training
retries, persisted credits/reserves/scrap, zero-reserve recovery and revised Endless
uncapped consumption-based refill. Existing editing/refund/color/collision/rotation
and deterministic tests remain in the actual bundled simulation suite.

Reference replays manufacture and process legal pieces through Game APIs. Training
01/02 each cover six distinct delivery orders; Training 03 covers all 36 pairs of
orders. Each of four ordinary jobs passes seeds 1 through 32 and 1907. No claim is
made about arbitrary seeds or future generated puzzles. Full starting rows are
allowed; full target rows are rejected. Simple material conservation is validated.

The real PlaySession input integration navigates menu/training/terminal/reclamation/
fabrication/reports, manufactures shapes with mouse inputs, delivers by piece ID,
checks +12 and -12 reserve changes and credits, cancels/confirms abandonment, returns
to independent Endless and preserves the authoring document and revision. It also
checks blueprint overlay toggling, bundled source consistency and generated assets.

### Graphical observations and export

Native Windows standalone inspection at 1280x720 confirmed menu, training briefing,
career workstation, persistent blueprint/overlay, contextual hint, job cards,
mouse job acceptance, abandonment confirmation/report and return to terminal.
Disposable visual fixtures under build/ advanced training and reclamation using
the real reference simulation to inspect later screens: successful reclamation
displayed reserve 24 to 36, pay 20 plus bonus 5, credits 75, and the updated terminal.
These fixture-assisted visual checks supplement the unmodified real-input loop;
they are not a claim of manually playing every assignment.

Inspection caught poor waste-label contrast and an invalid efficiency percentage
on abandoned jobs. Dark marker backing and NOT RATED failure feedback corrected
these. A subsequent native capture confirmed clear W markers on Deep Slot waste.
Career Processing score/lines were separated to keep larger values away from the
blueprint. Full Processing playability is covered by input integration; extended
player visual/usability acceptance remains open.

The unmodified project also ran inside the enlarged editor viewport: menu, briefing,
blueprint and fabrication were readable, capture consumed its activation click,
and an actual mouse placement updated the builder/cost. Stop restored the three
authoring entities. No physical DPI-switching or non-Windows visual claim is made.

The final Release archive is `build/BlockForge-M02.zip`, extracted under
`build/BlockForge-M02/`. Verification returned ok with 32 files and its gameplay
bundle matches final source byte-for-byte. The copied executable independently
presented eight Vulkan frames, simulated eight fixed steps and updated one script
instance (`build/blockforge-02-delivery-smoke.log`). Packages remain uncommitted.

### Review and limitations

The full diff was reviewed for settlement/exploit paths, completion ordering,
metadata ownership, input/phase transitions, reference legality, generated bundle,
layout, naming, tests and scope. git diff --check passed. No engine API, dependency,
BlockFall or branding change was required. Career persistence is session-only;
closing runtime or stopping editor Play loses progress. Balance is provisional,
and very small views remain limited by the geometric font and available pixels.
Linux/macOS and sanitizer execution were not performed on this Windows host.
Deferred systems remain documented as plans. Milestone 02 stops for user playtesting.

## BlockForge Milestone 02B

### Storage and career behavior

The BlockForge integration exercises the Lua storage bridge against a disposable
filesystem namespace, binary byte round trips, missing data, replacement, namespace
separation, invalid keys and rejection of an oversized write without losing the
previous record. A ScriptWorld without a host store reports disabled for reads and
writes. The editor PlaySession path has no host store and continues to use temporary
slots. Gameplay coverage includes malformed/profile version rejection, independent
career records, exact scrap and reserve values, acceptance checkpoint replay,
abandonment, one-time rewards and settlement, and deletion confirmation through
real inputs. Existing reference replays are still included.

### Standalone and export

A disposable standalone scene used the real controller, storage API and reference
simulation to settle Basic Fabrication. Relaunch restored Training 02. A second
relaunch after spending four units in Training 02 restored the same accepted order
with 12 material and no unfinished production. These automated process restarts
used the development namespace and a workspace-local substitute for LocalAppData.

The verified 32-file Release export (build/BlockForge-M02B.zip) contains the exact
final gameplay bundle. A native window check opened the unmodified export, created
Career 1 using the slot picker, closed the window, reopened the same executable and
continued Career 1. The briefing displayed the interruption notice. The package
wrote record-profile.dat beneath its expected package namespace in the isolated
LocalAppData test directory. No player save was touched. The graphical check
covered slot creation and continuation. Training completion across launches was
verified by the standalone reference fixture.

The profile uses one atomic record with versioned career entries. An unreadable
profile blocks Career pending backup restoration. Concurrent writers to the same
namespace and power-loss durability were not tested. Linux/macOS and sanitizer
execution were not performed on this Windows host.

### Release validation

The Windows Release configure/build and GPU-enabled suite passed 119/119 checks
in 157.00 seconds (build/blockforge-02b-release-final.log), including BlockFall,
BlockForge, and their packaged Vulkan smoke tests.

### Debug validation

The Windows Debug configure/build and GPU-enabled suite passed 119/119 checks
in 275.30 seconds (build/blockforge-02b-debug-final.log). Working and staged
git diff --check passed.

## BlockForge Milestone 02C

### Debug validation

Windows Debug configure, build and GPU-enabled CTest passed 119/119 checks in
321.22 seconds (build/blockforge-02c-debug.log). After visual adjustments, all
three focused BlockForge checks passed in 90.90 seconds
(build/blockforge-02c-debug-deliver.log).

### Release validation

Windows Release configure, build and GPU-enabled CTest passed 119/119 checks in
153.44 seconds (build/blockforge-02c-release.log). Final focused BlockForge checks
passed 3/3 in 22.88 seconds (build/blockforge-02c-release-deliver.log).

The focused checks cover outside-frame geometry, measured text widths and wrapping,
layout bounds, button hits, inspect-before-accept behavior, disabled acceptance,
existing save round trips, reference solutions, career settlement and standalone
export. Both full suites included the existing BlockFall checks.

### Graphical checks and export

The native 1280x720 content window showed the main menu, slots, briefing,
fabrication, Processing, pause, job terminal and work order report. Disposable
fixtures advanced real reference work orders to reach later screens. The corrected
terminal was also checked maximized on the 1920x1080 desktop, with normal Windows
chrome and taskbar reducing the actual client height. An unaffordable order
remained inspectable and Enter left it unaccepted. Confirmation distinguished
the destructive action. The docked editor Play viewport showed menu, slots,
briefing and fabrication. Input capture and the full-board toggle worked.
An interim mesh-name collision faulted the editor briefing and was corrected.
The editor briefing and gameplay were rechecked after the fix.

Visual inspection corrected title/count spacing, adjacent preview labels and the
empty target label. The verified 32-file Windows archive at build/BlockForge-M02C.zip
includes the exact final bundle and the Noto Sans CJK license. The copied runtime
presented eight Vulkan frames. The packaged game also continued a copied 02B save
in isolated storage and showed the interrupted assignment at its original briefing.
Working and staged git diff --check passed.

Very small viewports still limit readable text and grid detail. The glyph set covers
printable ASCII. Linux, macOS and the sanitizer preset were not run on this Windows
host.

## BlockForge Experimental Puzzle Pack 01 — December 16, 2026

### Puzzle verification

Integration.BlockForgeGame solved all five supplied references with Game:Add,
Begin, Move and Drop. Irregular Reclamation and Reclaim and Reshape each produced
six distinct successful delivery traces. Line counts were 0, 2, 1, 0 and 2,
respectively. Default recovered material matched those counts at six per cleared
ten-cell row. The same integration drove the developer menu, solved Interlocking
Assembly through actual input, checked the result screen, restarted with 12
units and returned to puzzle selection.

### Windows export and playtest

The 32-file developer archive (build/BlockForge-PuzzlePack01.zip) verified.
In its native window, the picker showed five entries, Wide Chamber Construction
loaded at 14×14 with 24 material, R cleared a draft immediately, and M returned
to the picker. A copied career save in isolated storage retained its exact SHA-256.
Only default reference solutions and the stated permutations were verified.
Linux, macOS and sanitizer validation were outside this Windows run.

### Release validation

The Windows GPU-enabled Release workflow passed 119/119 tests, including existing
BlockFall, BlockForge and runtime exports. The final focused BlockForge integration
passed after the developer configuration checks were tightened.

### Debug validation

The Windows GPU-enabled Debug workflow passed 119/119 tests. Its final focused
BlockForge integration also passed. Working and staged git diff --check passed.
