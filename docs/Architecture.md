# Aster architecture and delivery plan

## Phase 2 editor work

The user-authored brief is preserved in [Phase2.md](Phase2.md). Preserve the
conditionally accepted engine/runtime foundation while improving the editor.
The delivered sequence is persistent gameplay focus; text context menus; native project
pickers/recent projects/startup; compact menus/toolbars/docking/theme/scaling;
attached-component inspector; viewport grid/orientation/tools/shortcuts; branding
and optional Windows console. Implementations and observed checks are recorded
below and in Validation.md. Mac publisher validation remains deferred.

The first increment is implemented: an editor-only GameplayFocus owner
captures on a running viewport click and releases on Escape, outside clicks,
application focus loss, pause/stop/fault or a hidden viewport. Capture survives
hover changes and temporarily disables ImGui keyboard navigation; editor camera
navigation/picking remain separate. All 107 Debug/Release tests passed. Repeated physical arrow/letter controls and
Escape release have user confirmation. Native CI outcomes and remaining Phase 2
work are tracked in Validation.md.

Editor text, scalar and vector fields now share an editor-only TextWidgets
adapter with right-click Undo, Cut, Copy, Paste, Delete and Select All menus.
Selections and undo records stay in the pinned ImGui text engine; paste is a
single callback edit, without synthesizing global shortcut events. Read-only,
disabled and password fields restrict actions. Clipboard drafts are bounded,
filtered UTF-8, and oversized replacements are disabled rather than truncated.
Numeric conversion uses ImGui's existing data-type adapter; document commits and
validation stay with their existing callers. This adapter deliberately checks
the exact ImGui version because it uses internal text-state/undo interfaces.
Native project-file and parent-directory pickers now use pinned NFDe 1.2.1
behind an editor-only synchronous adapter. Manual paths remain available.
Startup offers New/Open/Recents, and all GUI open sources share an owned pending
path and unsaved-change confirmation. RecentProjects keeps twelve bounded native
paths in versioned UTF-8 preferences, with atomic publication/external-edit
detection and no scene-history coupling. Preference errors preserve the file;
smoke/no-layout sessions bypass persistence. Linux GTK 3 is an editor build
dependency; runtime and headless targets do not acquire it.

EditorChrome now produces owned UI requests from read-only snapshots for the
File/Edit/View/Project/Help menus and compact playback toolbar. The owner applies
scene/history/project operations through existing validated paths. The dockspace
uses toolbar/status pixel insets rather than fixed-height Scene/Diagnostics bars;
Assets and Diagnostics are docked and Project tools open on demand. View controls
panel visibility, reset and 75–200% scale. A graphite/cool-blue style is rebuilt
from base dimensions outside frames. Version-2 layout preferences retain scale
and visibility while loading version-1 docking data with defaults. Keyboard
shortcuts yield to text editing and gameplay capture. Newly exposed modal hosts
settle before consuming queued project requests.

InspectorSections now exposes attached components as collapsible sections and
an Add Component menu containing missing types. Requested components open owned
UI drafts; asset paths and other values are validated only when applied through
the existing SceneDocument transaction. Physics remains a paired body/collider
operation, supplying an identity transform when absent. Cancelling a draft has
no document/history effect. UUID-scoped widget IDs keep entity collapse/text
state separate, property widths align and hidden Inspector bodies are skipped.
Inspector text fields opt into responsive labels: narrow/scaled layouts move
labels above full-width controls and wrap vector components in row-major order.
Native text IDs, callback metadata, selection and undo records survive reflow.
Input validation rejects invalid frames/arguments/callback flags before changing
ImGui ID/width/group scopes. Entity action buttons wrap when necessary.
ViewportTools now presents Move/Rotate/Scale buttons, focused W/E/R shortcuts,
F framing, front/perspective presets and a View menu for scene-camera preview,
asset reload and authoring guides. Shortcuts yield to text, popups, gestures,
playback and gameplay capture. Display-only orientation changes preserve the
editor focus/distance and do not edit the authored camera. Optional Y=0 grid,
world-origin axes and a camera triad are bounded foreground ImGui overlays;
homogeneous Vulkan-volume clipping precedes division and a grazing-angle fade
avoids dense edge-on grid bands. They are hidden during playback and authored
camera preview and omitted from scene-image captures. Grid is off by default;
guide toggles are session-local.

EditorBranding generates the Windows ICO, copied PNG preview, immutable window
pixels and ImGui wordmark geometry from one bounded SVG source. The current
approved Orbit mark has a geometric A, centered gold eight-point star,
smooth orbit and upper-right planet, with flat colors and slanted darker-blue
lower bars. Bounded cubic SVG paths flatten into shared raster/wordmark contours;
replacement and resource details are in [Branding.md](Branding.md).
Windows embeds icon resource 101 and applies the
same mark to the window/taskbar; shortcuts can inherit the executable icon. The
editor now has a GUI entry point and an optional --console attachment, preserving
redirected streams and agent/shutdown output. GUI launches without a diagnostic
destination receive a bounded native error dialog on failure. CLI/runtime entry
points remain separate. Console association is process-owned and retained through
CRT teardown; early local detachment invalidated standard handles during a
reproduced startup-error exit. Pipes, files and NUL suppression are preserved.
Other platforms use the wordmark and retain their native
window icons. Phase 2's requested feature increments are implemented and its
acceptance gates are reasonably satisfied within the tested envelope. All 14
jobs for source `239841b` passed in
[CI run 49388232224](https://github.com/NeightUp/Aster/actions/runs/49388232224),
including the retried macOS Release graphics job. Native usability checks and
remaining limitations are recorded in Validation.md and ProductionAcceptance.md.

## Delivered foundation

- C++20 static `Aster` library with a public `Aster::Aster` CMake target.
- Headless scene with opaque entity identities, a default tag, arbitrary typed
  components, deterministic entity snapshots, and explicit validation errors.
- CTest behavioral suite and a runnable core validation scene.
- Debug/Release presets, optional Unix sanitizers, warnings as errors, and CI
  configuration for Windows, macOS, and Ubuntu 24.04. Configuration alone does
  not establish that those CI jobs passed.
- Optional checksum-verified portable Windows toolchain, local to the workspace.

CI groups runs by workflow name and Git ref, cancelling superseded runs when a
new commit starts in the same group. Branches and PR refs keep separate groups.
Only the latest source needs a full matrix before acceptance; cancelled older
runs remain recorded as cancelled, without inferring a test pass. Existing runs
created before this policy are outside its group. This scheduling policy does
not diagnose unrelated runner-side cancellations. Graphics CI now configures both
Debug and Release for each target OS, alongside the existing headless matrix and
two sanitizer jobs. Configuration-dependent SDK tools and artifact names follow
the selected build. The expanded 14-job matrix passed for 376a52e, 33d4ab7 and
5e1d5bb, including Windows manifest/deep project checks and portable UTF-8
validation. The 470a390 matrix also passed all 14 jobs, including escaped glTF
assets through native exported startup on Linux/macOS. Later presentation
changes passed all 14 jobs in the 0d5dac6 matrix, including strict Linux and
macOS presentation completion/failure checks. Later signing compatibility
checks passed all 14 jobs for 3c4a322. The 592f45c matrix subsequently passed
all 14 jobs, including GUI context ownership and version-3 signed macOS QA
archive creation, native verification, startup and artifact retention.
Windows hosted graphics jobs audit/build/package while local Windows GPU tests
remain separate from Linux/macOS hosted presentation checks.

## Graphics bootstrap and scene math

- Immutable pins and retained notices for GLFW 3.4, GLM 1.0.1, NVRHI, and Vulkan
  headers. Dependency cache is shared across configurations; existing checkouts
  must match the pinned commit. No system Vulkan SDK is required to compile.
- `AsterGraphics` static library, isolated from the headless scene core, and an
  `AsterRuntime` executable with Vulkan 1.3 device/queue setup, timeline semaphore
  support, NVRHI validation, optional Khronos validation, and orderly teardown.
- GLFW windows, FIFO swapchain presentation, framebuffer resize recreation,
  zero-size framebuffer deferral, and per-image presentation semaphores.
- Headless GPU clear/readback verification and context recreation; an automated
  window smoke test presents frames and resizes before exiting.
- Transform and perspective camera components. World is right-handed, +Y up,
  camera forward -Z. Matrices compose translation * normalized rotation * scale.
  Projection maps depth to [0,1] and flips Y for a positive Vulkan viewport.
  The NVRHI adapter compensates for its negative viewport height so these public
  camera matrices preserve image orientation. GPU tests use asymmetric geometry.

Rendering includes an indexed-mesh preview with all five glTF material maps,
color-space-correct texture mips, tangent-space normals, vertex/material factors,
metallic/roughness direct lighting, alpha masking/blending, and
D32 depth testing. Scene meshes render linear radiance into RGBA16F with D32 depth;
a separate fullscreen tone/exposure pass writes the display image before UI
composition. The editor viewport and runtime preview share this path.
`SceneRenderer` owns asset preparation, model/environment GPU caches, sky and
mesh drawing without editor dependencies. `AsterRuntime --scene` loads authored
scene meshes, HDR environments and cameras through it. Unlit
materials skip lighting but receive the same global display transform.
Graphics submissions remain synchronous: Present waits on NVRHI's graphics
timeline at the exact submitted value, then collects completed command resources.
It does not drain queued presentation every frame. Acquire semaphore reuse is
protected by graphics completion; presentation semaphores remain per-image.
Resize, shutdown and interrupted-recording cleanup still wait for device idle.
Frame pipelining remains performance work; the delivered lighting passes and their
limits are described below. One Vulkan context
is supported per process because the static NVRHI backend uses a global dispatcher.
Blended primitives are ordered globally by bounds-center clip depth after the
opaque pass, using source-over composition and depth testing without depth writes.
They are excluded from shadow/SSAO depth. Equal-depth centers retain scene order;
intersecting/self-overlapping transparent geometry remains a sorting limitation.
The window must outlive its context, and all window operations use the main thread.
Present rejects recursive calls before acquiring an image. A callback may catch
that logic error and finish the original frame. Parameter-only validation errors
leave presentation usable; exceptions during native/frame work fault further
presentation until context destruction/recreation, preventing retries from
retaining more unpresented images. Original exception types are preserved.
Minimized/out-of-date resize handling remains recoverable. Interrupted command
recordings still submit/wait/collect before teardown; frame scheduling remains
serialized. Graphics.PresentationFailure covers these paths with real WSI/GPU work.

The editor GUI renderer captures its owning ImGui context at construction,
rejects missing/duplicate renderer attachment and requires that context for
Draw/readback. Destruction temporarily selects the owner and restores the
caller's previous context, including a null selection. The graphics device and
ImGui context must outlive the renderer, and the caller still serializes graphics
frames. Viewport GPU tests cover context rejection, cleanup isolation and normal
rendering afterward; this does not diagnose the earlier intermittent editor crash.

Khronos validation is enabled when available; `--require-validation` fails clearly
if it is absent. NVRHI validation is always enabled.

`ASTER_BUILD_GRAPHICS=OFF` keeps the build display/driver-independent. GPU CTest
registration is explicitly opt-in with `ASTER_RUN_GPU_TESTS=ON`; missing hardware
is a test failure, not silently skipped. CI compiles graphics on all platforms
and uses Mesa software Vulkan plus Khronos validation on Linux. macOS runtime
validation still requires a MoltenVK-capable environment.

The renderer and export workflow have the limits described below.
The integrated validation game exercises all eleven current serialized component
types and the public Lua gameplay API.
The application entry points share owned UTF-8 argument copies. Windows uses
the native [Unicode command-line parser](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-commandlinetoargvw)
and checked UTF-16 conversion, while explicit UTF-8/native path adapters are
shared by CLI, GUI and agent project operations.
Core portable asset-path validation rejects malformed UTF-8 directly, including
overlong encodings, surrogate code points and values above U+10FFFF, before
filesystem conversion or serialization. Its 4096-byte limit remains byte-based;
no normalization or case folding is added to asset references.
The glTF preflight rejects malformed percent escapes and decoded NULs in external
buffer/image URIs before a C filename is passed to the resource loader.

## Rigid body simulation

Pinned Jolt 5.7.0 supplies CPU rigid bodies behind a headless, single-threaded
`PhysicsWorld` adapter. Box, sphere and capsule components support static,
kinematic and dynamic motion, mass, friction, restitution, gravity scaling,
sensors and continuous collision detection. Scene persistence and transactional
inspector/agent authoring share validation. Runtime advances bodies at 60 Hz with
bounded catch-up and updates shared scene rendering. See `docs/Physics.md` for
ownership, scale limits, fault recovery, commands and outstanding features.
Lua lifecycle callbacks control entity transforms, creation/destruction and body
commands. Each entity owns an isolated, memory/instruction-bounded Lua 5.5.1 VM;
script references share editor/agent history and scene persistence. Runtime calls
scripts before physics. See `docs/Scripting.md` for callback ordering, error
semantics and API coverage. Validated prefab spawning preserves components,
assigns fresh UUIDs and supports Lua placement with rollback on failure; see
`docs/Prefabs.md`. Keyboard/mouse/focus input feeds shared Lua snapshots with
fixed-tick transition consumption; see `docs/Input.md`. Lua can add, read, update
and remove camera, mesh, environment, directional light and render settings
components with validated writes. Script-reference and audio-source setters
preflight limits and preserve values on rejected writes; lifecycle/audio adapters
apply changes during their normal synchronization. Lua and native callers can
create/change/remove complete physics bodies through an atomic headless scene
adapter, with shared validation and rollback. Contact
callbacks and other shape queries remain pending. Closest-hit
segment ray and bounded narrow-phase sphere-overlap queries are available in the
physics adapter and Lua; overlap results are unique bodies in creation order.
Body-overlap queries use the entity's transformed collider, exclude self and
include sensors and sleeping/static geometry. These snapshots do not expose
solver contact events or callbacks, whose sleeping-body semantics differ.
See `docs/Physics.md`.
World-space angular velocity and dynamic angular impulses use the same live-body
ownership checks, finite bounds and Lua synchronization. Rotated inertia affects
impulse response; kinematic velocity commands override target auto-stop.
Editor play/pause/single-step uses an isolated scene clone with default offline audio,
shared GUI/agent controls and protected authoring history; see `docs/PlayMode.md`.
The viewport can select its preserved editor orbit camera or the first authored
scene camera through GUI/live commands. Camera values refresh from the visible
scene without retaining scene/component pointers. Missing cameras fall back to
the editor view; selection is ephemeral and does not enter document history.
Agents can read bounded top-left RGBA8 images of the last rendered viewport.
GPU readback stays on the editor thread; owned image encoding also builds
headlessly. The Python client validates and writes PNGs without another library
or server-side filesystem writes. Capture leaves view and document state intact;
it excludes GUI/gizmos and can return an older image while minimized.
Paused play also accepts revision-checked, bounded input snapshots for one tick.
The shared PlaySession temporarily supplies those values to Lua, restoring its
borrowed input service even on faults; agent commands never synthesize desktop
events. Scene/history ownership and physical running input remain unchanged.
Runtime camera selection uses owned value snapshots and is refreshed after
gameplay changes, so camera removal/replacement does not retain component
references. With none available it keeps the last view until a camera returns.

## Audio foundation

Pinned miniaudio supplies immutable bounded WAV/FLAC/MP3 clips, stereo 48 kHz
mixing, opaque voice ownership, looping, pause/resume, volume and spatial controls.
The default offline engine supports deterministic device-free checks; explicit
Device output opens hardware. See `docs/Audio.md` for limits and lifetime rules.
AudioSource scene components, bounded root-confined caching, inspector/agent
authoring and Lua play/stop/pause/resume controls are integrated. Runtime follows
the camera listener and offers silent offline mixing for automated integration
checks. Windows default-device playback/shutdown passed with the user's audible
confirmation; other device/platform checks and streaming remain pending.
Editor play now offers explicit audible preview, with default silent GUI/agent
starts. Master pause preserves voice state/playheads, applies before lazy device
creation and suspends device output during paused steps. Stop pauses before
cleanup and faults release output. Software checks cover the controls; the user
confirmed Windows default-device editor playback, pause, resume and stop.

## Scene persistence

SceneDocument publishes canonical bounded text alongside each validated scene.
Save returns an owned copy; GetSnapshot borrows text until document mutation,
move or destruction. Read-only scene access prevents independent cache mutation.
Load validates canonical size before publication, including compact input whose
pretty persisted form would exceed the byte limit. History and gesture rollback
publish scene/text together. Project modified checks compare cached text.

EditorSceneSnapshot owns visible-scene text and parsed JSON, keyed by document
revision, play-control revision, tick count and play/edit mode. Hierarchy,
Inspector and viewport reuse it while idle or paused, and refresh after GUI edits,
gestures, running ticks, steps and faults that mutate a clone before advancing its
tick count. A second refresh after Inspector edits keeps viewport updates current
within that frame. The cache keeps no scene/component pointers; borrowed data
expires at its next effective refresh. Active simulation and large edits still
perform synchronous serialization/validation. Frame pipelining remains separate
performance work.

Bounded JSON inputs first use the upstream public SAX interface to reject
duplicate decoded keys, excessive nesting and malformed text, then use its
ordinary DOM parser. This avoids the pinned filtering callback parser's repeated
scans of growing parent arrays. Scene, command, project and package readers use
the shared validation; file-size and component limits are unchanged.

Entities have immutable persistent UUID metadata in addition to their opaque
process-local handles. `GetUUID`/`FindEntity` map between them; loading or restoring
a UUID never revives an old handle. UUIDs are random version 4 identifiers, not
security tokens. Duplicate UUIDs are rejected within a scene.

Versioned JSON serialization covers Tag, Transform, Camera, MeshRenderer,
Environment, DirectionalLight, RenderSettings, RigidBody, Collider, Script and
AudioSource. Loading
constructs an isolated owned scene before callers replace their current scene.
Unknown components/fields, invalid numbers, duplicate JSON keys/IDs and unsupported
versions are rejected. Saving unregistered component types fails to prevent data
loss. See `docs/SceneFormat.md` for the schema and input bounds.

## Editor document model and agent tools

The standalone editor depends on `AsterEditorCore`, which contains
the headless `SceneDocument` model. Versioned command packets use JSON Patch with
schema validation and transactional replacement. Bounded snapshot undo/redo is
shared between GUI operations and agent commands. Selection uses UUIDs
because edits replace the scene and invalidate runtime handles.

`AsterSceneTool` validates, inspects, normalizes and applies command files without
graphics. It writes machine-readable results or complete scene JSON to stdout and
never changes input files. See `docs/AgentCommands.md`.
Inspection reports all serialized component names rather than a partial manual
list; it preserves entity ordering and does not load referenced assets.

An opt-in authenticated loopback HTTP agent endpoint controls the running editor:
scene reads/edits/history, UUID selection, project open/save, asset reload, framing
and shutdown. It marshals bounded requests onto the editor thread and uses UUID
revision preconditions to reject stale writes. GUI gestures exclude agent
mutations. The separate `AsterEditorAgent` target owns the pinned HTTP dependency;
the runtime does not link it. See `docs/LiveAgent.md` and `tools/EditorAgent.py`.
Transport tests now build independently of graphics so the headless sanitizer
configuration also covers the HTTP adapter and pinned implementation. The
expanded 55-test Linux sanitizer suite passed CI for `16f80ee`.
The separate Linux thread-sanitized preset instruments transport/export tests
and their linked dependencies for race detection. Transport/export checks and a
deliberate-race detection probe passed hosted Linux CI for 4277e3e. This does not
establish that either earlier intermittent crash is fixed. Later Windows LLDB
stress captured a transport failure in WSAPoll during concurrent listening-socket
close. AgentServer now closes that socket on the listener thread through bounded
queue idle/enqueue callbacks and joins before final cleanup. A 10 ms idle interval
services shutdown without traffic; the four-worker/eight-socket queue bounds
remain. Validation.md records follow-up results; the earlier editor failure has
the same exception signature but no captured caller stack.

`AsterEditor` uses pinned Dear ImGui with its GLFW platform adapter and an owned
NVRHI renderer, including dynamic font textures, clipping and vertex offsets.
The editor provides entity creation/deletion, UUID selection, tag, quaternion,
position/scale and mesh-reference inspection, shared undo/redo, and GPU diagnostics. Inline edits
commit on Enter. Versioned project loading, root-confined asset resolution and
atomic scene saving with external-edit detection are implemented. Shared project
creation provides a validated starter camera scene, manifest and export recipe
through GUI, CLI and revision-checked agent commands, with existing-path and
unsaved-change protection; see
`docs/Projects.md`. A dedicated color/depth scene viewport supports orbit/pan/zoom,
frame-all, explicit asset reload, mirrored transforms and shared GPU assets.
The selected entity has world-space translation/rotation and local-axis scale
gizmos, with one undo entry per drag and Escape cancellation. Each operation
changes only its own transform field. Scaling preserves existing axis signs;
zero axes remain zero. Pinned ImGuizmo and `AsterEditorUI` are editor-only.
Viewport clicks select the nearest triangle within the camera clip range and
clear selection on empty space. Picking accounts for face culling and mirrored
transforms; mask/blended alpha coverage is not sampled. Queries are bounded to three
million triangles, with world bounds used for rejection and nearest-first pruning.
Camera projection authoring and adding/removing Tag/Transform components share
the inspector's validated history model. Physics dependencies reject removing
Transform while a body/collider remains. Window positions and docking persist in
an adjacent, versioned EditorResources/EditorLayout.json preference file, separate
from projects/history and shipping content. Native paths, bounded data, atomic
publication and external-edit checks preserve existing preferences on failures.
Invalid preferences disable layout persistence with a diagnostic; --no-layout
uses defaults without touching the file. Smoke tests automatically bypass it.
The dockspace is bounded between the compact toolbar and status bar, preserving
the old host identity when migrating saved layouts. View > Reset Workspace
restores Hierarchy/Viewport/Inspector and the lower Assets/Diagnostics tabs without
changing project history. CPU tests cover restored/resized/reset panel bounds,
appearance migration and scale/shortcut ownership; native observations are in
Validation.md.
The separate AsterEditorPreferences target uses ImGui core without GLFW/Vulkan
in headless builds, allowing the same layout checks in the sanitizer preset.
It is not linked into Aster or the shipping runtime.
Broader authoring polish remains; this is not the finished editor.
The dockable Assets window and read-only assets.list command share the owner-thread
ProjectAssets directory listing API. It returns portable UTF-8 paths and byte
sizes, directories first, without touching scene/history or reading asset contents.
Navigation stays within the open project and rejects symlinks. Listings bound
directory entries/path bytes, report skipped unsupported names/file types, and
reject incomplete reads. The UI refreshes explicitly and copies selected paths
for inspector fields. These are filesystem snapshots, not asset imports or locks.
The Assets window can request prefab insertion through ProjectDocument, also
exposed as the revision-checked prefab.instantiate command. A prepared scene copy
uses the native prefab loader/combined validation; one SceneDocument::Apply
publishes the result and history. New UUIDs survive redo; selection rebinds by UUID.
Empty or rejected insertions preserve document state, and source files are not
written. Prefabs remain independent copies, without links or overrides.
`AsterEditor --smoke` exercises rendering, document history and window resize.
Its pinned OFL-licensed Noto Sans CJK font remains editor data in adjacent
EditorResources, excluded from runtime installs. The editor owns the font bytes
until ImGui context destruction; glyphs are baked on demand through the existing
texture-update backend. Shared ImGui targets use 32-bit character storage.
The smoke also checks CJK glyph availability and GPU text pixels.

Live agents can navigate the editor orbit camera using the same pixel/wheel
deltas as GUI orbit/pan/zoom. The owner-thread adapter validates bounded numeric
inputs, document revision and gesture/export guards; play is allowed without
simulation advancement. Navigation preserves authored scene/history/selection,
and active scene-camera preview ignores it. Rejected pans preserve the entire
orbit state. Readback returns the last completed image, not a synchronous redraw.

Entity duplication in the Inspector and live endpoint uses
SceneDocument::DuplicateEntity. It appends a serialized copy with a fresh UUID
through one validated Apply/history operation. All serialized components,
including absent components, are preserved; combined global limits still apply.
Undo removes the copy and redo restores its UUID; selection rebinds by UUID.
Invalid sources, active gestures and combined-budget failures preserve document
state. No asset files are copied or prefab links created.

Hierarchy drawing uses a pure ImGui panel adapter without a GPU/platform backend.
Uniform row clipping submits only visible entities, preserves offscreen UUID
selection and respects gesture-disabled input. Names render literally, including
ImGui hash markers, with UUID-scoped item identities. The adapter keeps no scene
or snapshot references and reports submitted row counts for diagnostics/tests.

## Static asset import

Pinned cgltf and stb_image adapters import static glTF/GLB triangle mesh data,
PBR material inputs, textures with decoded pixels, and node transforms. Input,
allocation and geometry limits are checked; external resources stay beneath the
source asset directory. Streaming UTF-8 JSON normalization before cgltf resolves
escaped keys, names, resource URIs and surrogate pairs, preserving GLB binary
chunks while updating JSON/header lengths. It rejects malformed text, NUL strings
and JSON depth beyond 256; source/output remain bounded to 64 MiB. Owned normalized
input outlives parser/BIN views and stays within the cgltf allocation budget.
An owned escaped-asset project uses shared document commands and validated export
planning; its opt-in GPU check runs the extracted runtime and Lua references.
Hosted Windows coverage is packaging-only; Linux/macOS GPU coverage is configured
separately and recorded after observation.
HDR float decoding is also available for later IBL work.
`MeshRendererComponent` references a model path/mesh index and participates in
scene validation, serialization and agent inspection. GPU mesh upload and an unlit
preview pass are implemented. `SceneAssets` shares immutable models, resolves
references beneath the project root, computes transformed mesh bounds and checks
scene draw budgets. Its cache retains at most 16 model/environment assets / 256 MiB of payload;
reload is explicit. MeshRenderer selects a raw glTF mesh in entity-local space;
glTF node transforms apply to whole-model previews, not to this mesh reference.
Pinned MikkTSpace generates missing normal-map tangents, splits mirrored UV
seams, and preserves the glTF flat-normal/tangent rules within geometry budgets.
Material-map sampling and the HDR/display pass are implemented. Diffuse IBL is
available along with split-sum specular IBL and a perspective HDR sky background.
Up to four authored directional lights contribute linear direct PBR illumination;
entity rotation controls direction, and inspector/agent edits share validation
and history. Directional shadow maps use bounded light-space camera fits and
filtered depth comparisons, preserving alpha masks and mirrored culling. See
`docs/Shadows.md` for limits and validation. A separate unbiased camera-depth
prepass feeds hemisphere SSAO and bilateral filtering, applied only to ambient
lighting in both editor and runtime. See `docs/AmbientOcclusion.md` for defaults,
tests and the remaining screen-space/temporal limitations.
An optional scene-wide `RenderSettings` component controls display exposure,
shadow enablement and SSAO enablement/radius/bias/strength through validated
inspector and agent edits. Defaults apply when the component is absent.
See `docs/Assets.md`.

`EnvironmentMap` owns HDR radiance, samples lat-long images and prepares diffuse
SH coefficients with exact spherical-texel integration. `EnvironmentComponent`
selects one root-confined HDR asset, intensity and rotation per scene, with codecs,
inspector authoring and shared agent/history support. The viewport evaluates the
diffuse coefficients on the GPU; see `docs/EnvironmentLighting.md`.
GGX cubemap prefiltering and correlated-Smith split-sum BRDF integration feed
shared linear GPU environment textures. Spherical-area-weighted source mips
filter each importance sample's footprint to reduce bright-light noise.
Material shading samples them by
reflection direction and roughness before the HDR display pass.
The sky pass samples the original radiance image with the same intensity/rotation,
preserves depth, and precedes mesh rendering. Public graphics headers expose NVRHI
types through the `AsterGraphics` target's public dependency.

## Scene contracts

`Scene` owns all entities and components and is neither copyable nor movable.
An `Entity` is a small value containing private scene/entity identities. It owns
no resources and contains no pointer. An entity identity is never reused inside
its scene, and a scene identity is never reused in the process. Exhaustion throws
instead of wrapping. These identities are not persistent UUIDs.

Scene operations are single-threaded. Separate scenes can be owned by separate
threads; the scene identity allocator is atomic. Component types must be unqualified
object types with nonthrowing destructors. Constructors/destructors must not call
back into their owning scene. Destruction ordering between component types is
unspecified, so destructors must not depend on other scene components.

`CreateEntity` adds a `TagComponent` automatically; names may be empty or duplicate.
Tags may be removed like other components. A failed creation leaves no live entity;
its identity may be consumed. A throwing component constructor leaves the entity
and its existing components unchanged. Duplicate addition throws `logic_error`
before consuming forwarded constructor arguments. A failed allocation may leave
an empty internal type storage; no visible component is added.

`IsAlive`, `HasComponent`, and `DestroyEntity` return false for a default, destroyed,
or foreign handle. `AddComponent`, `GetComponent`, and `RemoveComponent` throw
`invalid_argument` for such handles. Getting a missing component on a live entity
throws `out_of_range`; removing a missing component returns false. Both mutable
and const component access are available.

Components are independently allocated so references survive other entity and
component insertions. References expire when their component is removed or its
entity/scene is destroyed. Current storage favors simple, correct ownership over
cache efficiency; profile real scenes before introducing packed storage.

`GetEntities` returns a value snapshot ordered by entity creation. Adding/removing
entities does not invalidate that snapshot. Check `IsAlive` before accessing an
entry if earlier work might have destroyed it. Snapshots do not keep entities alive.

## Delivery roadmap and production acceptance

Distribution now has a runtime-only CMake install component with embedded shaders,
retained notices and static MinGW compiler runtimes.
MSVC builds also select a consistent static CRT across engine/dependency targets;
MSVC import inspection and packaging passed CI for `b684fb8`.
A read-only export planner validates explicit file manifests and scene assets through the shared project
model. The GUI preflight dialog and live export.plan command expose that same
validation with file lists and byte totals, preserving authoring state. Preview
results are not filesystem snapshots. The GUI and live agent export job install
the matching built SDK, run the existing verified packager off the editor thread,
and publish without replacing an existing destination. Owned SDK/staging files
are cleaned on completion/cancellation/failure. The worker never reads live scene
data; authoring writes/play are blocked during a job. Job status/cancellation use
fresh job identities alongside agent revision preconditions. Tool configuration
is generated by CMake and excluded from runtime installs. Development tools/source
must remain available for GUI exports; abrupt termination can leave a work folder.
An editor-only tool-process adapter provides explicit argv, bounded combined
output, cancellation/deadlines and owned child/job cleanup for packaging workers.
It invokes no shell and requires an absolute executable path. It is not an agent
command or a sandbox; process environment/CWD are inherited. Windows uses a
creation-time job and handle list (Windows 10+); Unix uses spawn actions, a new
process group, unreaped child identity and descriptor cleanup. See the [Windows process attributes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute),
[spawn](https://man7.org/linux/man-pages/man3/posix_spawn.3.html) and
[wait](https://man7.org/linux/man-pages/man2/waitid.2.html) contracts.
CLI ZIP export copies only listed files, revalidates staged assets, binds
SDK/binary hashes and writes a checked integrity manifest. Packaged startup finds
metadata/content in its executable layout without scene arguments or CWD coupling.
macOS graphics builds fetch pinned MoltenVK into .tools and use the same provider
for GLFW/NVRHI (adjacent in flat SDKs, Frameworks in applications). SDK/game
archives include hashed native libraries. Application ZIP loader/presentation and
all 11 hosted checks passed for 142dbea; signing/quarantine remain unverified.
macOS loader/package checks passed CI for `87541a6` and do not establish GPU support.
macOS renderer, SSAO, editor, gizmo/input/live-control and exported-game GPU checks
passed the graphics job for `764e2b4` on Apple's Paravirtual device through MoltenVK.
A pinned Ubuntu 24 runtime-only container check is configured to run exported
content without build tools, networking or writable game files. The image built
successfully, but its Xvfb launcher stalled as PID 1 before game startup.
Docker --init and an explicit PID guard corrected the readiness protocol. The
clean-container check and full Linux graphics job passed CI for ecf6854, including
archive retention. It uses Mesa software Vulkan and offline audio.
Remaining native deployment/signing and complete platform deployment
validation remain pending; see `docs/Export.md`.

The six original milestone areas now have implemented paths. Their current
delivery status is below; this is not a declaration of production acceptance.

1. Platform: pinned GLFW/NVRHI/GLM and Vulkan lifecycle, validation, swapchain
   recreation and shutdown are delivered. Windows hardware and hosted Linux
   Vulkan/macOS MoltenVK checks have passed for the recorded commits.
2. Scene data/assets: transforms, cameras, persistent UUIDs, eleven component
   codecs and static glTF mesh/material/texture ownership are delivered, including
   bounded decoding and exported Unicode/escaped-resource fixtures.
3. Editor: hierarchy, inspector, viewport, selection/gizmos, history, project
   loading, isolated play and background export are delivered. GUI/headless/live
   agent operations share the transactional document model and validation.
4. Rendering: PBR, HDR/display transform, HDRI IBL, filtered shadows and SSAO are
   delivered with pixel/readback scenes. Graphics submissions remain synchronous;
   GPU/platform results and remaining rendering limits are recorded separately.
5. Simulation: pinned Jolt bodies, fixed steps, Lua lifecycle/component/entity/
   prefab APIs and miniaudio are delivered. Callback ordering, failed writes,
   entity destruction and offline audio have behavioral coverage; Windows device
   playback has human confirmation.
6. Distribution: runtime-only SDKs, explicit asset recipes, integrity/dependency/
   license manifests and flat/macOS application ZIP startup are delivered.
   Native exported checks and the clean Linux runtime container have passed for
   recorded commits. Publisher signing and downloaded-package acceptance remain.

Continue production acceptance in this order:

1. Observe the complete native Debug/Release and sanitizer matrix for current
   engine changes. Preserve failures and diagnose them before claiming a pass.
2. The ad-hoc signing/sealed-resource checks passed both native configurations
   in the 3c4a322 matrix. Version-3 signed archive creation, native verification
   after extraction and startup then passed both macOS configurations for
   592f45c. Windows portable verification of the actual Debug signed/unsigned
   artifacts additionally confirmed both original SDK source binary hashes.
3. Publisher-signed/notarized macOS delivery and downloaded-package acceptance
   are deferred at the user's request on 2026-12-11. The user has no Mac available
   now and may arrange later testing with a friend. Resume that validation when
   a suitable Mac and publisher credentials are available; it does not block
   engine work or the existing native/ad-hoc CI checks. Clean-machine and broader
   hardware validation remain separate from hosted test results.
4. Retain the earlier intermittent Windows editor failure as unresolved unless
   reproduced and diagnosed. Profile real GPU workloads before further frame
   scheduling changes; passing stress checks alone do not diagnose that failure.

Runtime profiling now has an opt-in bounded --benchmark-frames mode with warmup,
fixed simulation/input, offline audio and CPU wall-time distributions for polling,
updates and presentation. It records resolution and validation configuration and
rejects mixed measured extents. These are application/driver-pacing measurements,
not GPU timestamps. Headless statistics/preflight and explicit native GPU checks
are separate; see `docs/Performance.md` for the contract and current validation.

Scene mesh preparation resolves each distinct authored model path once per call,
then reuses its immutable cache entry for shared instances and their bounds.
Per-instance component, mesh, draw-budget and transform checks remain active;
path confinement/existence are refreshed on every preparation call. The lookup
is not retained between frames and introduces no hot-reload policy change.

Keep the shared validation project current with every new component and public
scripting API. Update this roadmap and the acceptance map from observed results;
completing a milestone alone does not complete the original specification.

The runnable EngineValidation project now contains all eleven serialized
components and exercises the public Lua gameplay API. Headless tests use the
shared project and isolated play models, while GPU/export checks launch the same
content. See `docs/EngineValidation.md` for coverage and its limits.

The separate BlockFall project exercises a playable falling-block game through
public scene/Lua/input/rendering/audio and export APIs. Its generated Aster-owned
geometry includes counters and controls; seeded gameplay and authored starting
cells support reproducible behavioral checks. No game-specific component is
added to the engine. See `docs/BlockFall.md` for rules and example limits.

Windows application manifests opt the editor/runtime/scene tool/core validator
into long file I/O when permitted by existing OS policy. MSVC merges the manifest;
MinGW compiles an owned RT_MANIFEST resource. C/C++ warning options are scoped
away from RC compilation. The static library does not set process-wide policy.
Actual deep-path project/export tests are distinct from optional GPU checks.
Windows graphics executable paths currently remain below 260 UTF-16 code units:
a longer native binary location triggered fail-fast in the NVIDIA ICD during
headless vkCreateInstance on the local stack, including a child-only run with
implicit layers disabled (confirmed by loader logging). The precise private
driver failure remains unknown;
the provider adapter rejects this path before loading Vulkan. Asset and
project paths remain eligible for long file I/O; no machine settings are changed.

## Original specification acceptance map

The runtime layout adapter recognizes a physical .app/Contents/MacOS executable,
requires Info.plist and confines sibling Resources/Frameworks directories beneath
Contents. Packaged startup reads game metadata/content from Resources, and the
macOS Vulkan provider requires the confined Frameworks library rather than
falling back to a system provider for a broken application. Flat SDK/package
startup is preserved. New macOS SDKs advertise appBundleVersion 1 and export
version-2 ZIPs with MacOS/Resources/Frameworks roles and a canonical unsigned
Info.plist. Identifiers/versions are configurable through the exporter CLI,
macOS export dialog and revision-checked live export.start;
old SDKs retain flat version-1 exports. Verification checks layout, bounded plist
metadata and SDK-bound executable/library hashes. Both package versions verify
bounded UTF-8 startup metadata and the exact start-scene entry in Content, and
reject file/directory ancestor conflicts before extraction. Scene/asset decoding
remains in the shared engine-backed creation path. Portable opaque archive tests
are separate from the configured actual macOS exported loader/game checks;
native results are recorded only after observation. A further LaunchServices
open/log check passed macOS Debug graphics for 4712e3a, including custom live
export metadata. Both macOS graphics configurations subsequently passed in the 376a52e and
33d4ab7 matrices, including exported presentation. Download quarantine,
signing and notarization remain distribution work.

An explicit macOS export smoke mode now prepares a disposable ad-hoc signed
application, signs nested libraries before the outer bundle, verifies its seal,
requires resource-tamper rejection and restores the resource before native startup.
The original SDK-bound archive remains unchanged. Portable orchestration checks
exercise copy ownership and rollback; actual macOS signing/startup is configured
in both graphics CI configurations and passed all 14 jobs for 3c4a322. This is
signing compatibility validation, not publisher-signed distribution support.

The CLI additionally implements opt-in version-3 signed macOS archives. It signs
only staged copies, preserves the original SDK metadata/hashes as provenance,
records final signed payload hashes and the resource seal, and offers native
signature verification with optional publisher Team ID pinning. Developer ID
creation requests hardened runtime and checks Apple's Developer ID certificate
chain for both app and libraries. Unsigned CLI/GUI/agent exports remain unchanged.
Portable format/rollback tests use opaque fixtures; native ad-hoc ZIP extraction
and startup passed both macOS graphics configurations for 592f45c. Windows
portable verification also confirmed the real Debug artifact against its paired
unsigned SDK binary hashes. Real
Developer ID execution, notarization and downloaded-package acceptance still
require a publisher setup and native validation; see `docs/Export.md`.

| Requirement | Delivered implementation | Validation / remaining limit |
| --- | --- | --- |
| C++/CMake core and scene data | C++20 static Aster, opaque entities and eleven component codecs | Debug/Release behavior suites; headless sanitizer CI |
| Standalone editor and AI control | Hierarchy/inspector, viewport/picking/gizmos, persistent layout, history/project creation, isolated play, background export and authenticated owner-thread commands | Windows hardware and Linux/macOS graphics checks; broader authoring polish remains |
| Requested renderer | Static glTF PBR, HDR/display transform, HDRI diffuse/specular IBL, filtered shadows, SSAO and sorted alpha blending | Pixel/readback checks on Windows, Mesa Vulkan and macOS MoltenVK, including alpha blending; no skinning/animation |
| Physics | Jolt bodies/colliders, fixed steps, authoring and Lua body/velocity/impulse/kinematic/ray/overlap control | Headless behavior and runtime checks; contacts/joints/other shape queries are additional work |
| Gameplay | Lua lifecycle, entities/components, creation/destruction, prefabs and input | Integrated game exercises all 68 registered names, including entity equality, sphere/body overlaps and angular controls; dedicated error/ownership tests |
| Audio | miniaudio, authored sources and Lua controls | Offline tests on all three OSes and confirmed Windows device output; other physical devices remain unverified |
| Distributable game | Runtime-only SDK, explicit validated assets, native-library hashes, standalone ZIP startup and opt-in macOS signing tooling | Windows export/import audit, macOS signed ad-hoc startup and clean Ubuntu runtime startup pass; publisher/notarization validation is user-deferred |

The original feature paths and available automated/local-hardware acceptance
gates are now reasonably satisfied for the tested configurations. All 14 native
and sanitizer jobs for 4451b91 passed, including the exact-message shutdown-output
regression. Local Debug/Release suites passed 106 entries each; 60 normal and four
LLDB editor sessions and downloaded MSVC game hardware/visual checks add evidence.
See [ProductionAcceptance.md](ProductionAcceptance.md) for the gate-by-gate assessment.

Broader production deployment remains conditional on the user-deferred macOS
publisher checks and additional clean-machine/physical-device validation. The
historical intermittent Windows editor failure remains undiagnosed despite the
successful soak; no root-cause fix is claimed. These external gates and residual
investigation prevent an unrestricted production sign-off.

## Sources and decisions

Coding conventions follow the [Hazel developer guide](https://docs.hazelengine.com/HazelForEngineers/DeveloperGuide#naming).
The requested stack is [GLFW](https://github.com/glfw/glfw),
[NVRHI](https://github.com/NVIDIA-RTX/NVRHI), [GLM](https://github.com/g-truc/glm),
[miniaudio](https://github.com/mackron/miniaudio), and Lua. Integration versions,
licenses, platform constraints, and integration decisions are documented when
each dependency is introduced, rather than adding untested dependency scaffolding.

## BlockForge prototype

`Examples/BlockForge.asterproject` is a separate Lua-authored manufacturing and
falling-block game. Milestone 01 adds pure generic cell geometry and simulation,
a keyboard fabrication interface, finite seeded delivery, board persistence,
row clears, recovery/carryover economy, pause/restart and developer configuration.
The shipped Lua bundle is generated from separate source sections without adding
a runtime loader or weakening the sandbox. Runtime/core/editor APIs are unchanged;
no dependencies were added. PlaySession tests exercise the actual shipped code
and preserve the authoring document. Export/runtime GPU checks are explicit.
Current controls, supported settings and starvation rules are in
[BlockForge.md](BlockForge.md); future systems are separated in
[BlockForgeDesign.md](BlockForgeDesign.md). Mouse fabrication was deferred at Milestone 01 and delivered in 01B below.
Progression, special cores, external shipments and public distribution acceptance
remain unimplemented.

BlockForge's local Windows Debug and Release GPU-enabled builds each passed all
119 registered tests, including actual game/export startup and existing BlockFall
checks. Developer presets/public generation and a copied standalone archive were
also checked. Manual usability and non-Windows/sanitizer validation remain open;
see [Validation.md](Validation.md) for exact outcomes and limits.

## BlockForge Milestone 01B usability

Aster now accepts an owned InputViewport snapshot: actual game-image logical
rectangle, displayed camera projection and an occlusion gate. InputState provides
current and first-press-position world rays plus logical image dimensions through
three read-only Lua functions. Validation/inversion is in the headless runtime
core; hosts own window/viewport/DPI knowledge. Existing raw input queries retain
their behavior. The editor uses the authored camera during playback, restores its
authoring camera choice on Stop, gates pointer input after ImGui NewFrame, releases
capture for overlaid windows/popups and forbids editor camera navigation during
playback. The standalone host maps logical window bounds through framebuffer-aspect
projection. No BlockForge coordinates or mechanics entered engine code.

BlockForge now shares Layout.lua rectangles between rendering and hit testing,
with discrete mouse placement/removal, click buttons, all twelve collection tiles,
transactional edits, stable IDs and ten cosmetic colors stored on pieces/cells.
Editing leaves the original intact until save and adjusts only cost differences;
geometry/color metadata survives delivery, rotation, locking and row compaction.
The existing economy and seeded shuffle are preserved. Joined glyph row strokes
remove the prior per-pixel gutters; readable spacing and depth layers replace the
old crowded layout without a font/dependency addition. Physical Windows graphical
checks reproduced the old text issue and confirmed the new standalone/editor UI
and mouse interactions. Exact automated outcomes and remaining manual/platform
limits are recorded in Validation.md. No drag painting, mouse Processing controls,
core effects, progression or new economy system is implemented.


## BlockForge Milestone 01C layout and scrap recovery

Game-specific Lua changes separate the full-height processing board, fabrication
workstation, twelve-slot inventory and controls/economy/status footer. Processing
uses current/next delivery panels; paused/over states use an explicit board overlay.
Shared Layout.lua geometry continues to drive existing mouse hit testing. No C++
engine or input capability changed in this milestone.

Recovery converts the configured efficiency to integer millionths once. Whole
recovery is awarded at completed-cycle boundaries; sub-unit remainders persist in
a hidden buffer independent of unused whole-material carryover. Crossing one unit
releases a separately labelled bonus; restart resets both buffer and bonus history.
All amounts exposed as spendable material remain integers. Existing costs, row
clearing, seeded shuffle and default 60%-of-ten-cells recovery remain unchanged.
See BlockForge.md for the exact formula and its six-decimal precision boundary.
Future logistics upgrades and workstation-terminal presentation remain design notes,
not delivered mechanics. Validation outcomes are recorded in Validation.md.

## BlockForge Milestone 02 work orders

Career and Endless share Simulation.lua and Geometry.lua. WorkOrders.lua validates
seven authored definitions, Objectives.lua compares exact occupancy and tracked waste,
Economy.lua owns recovery/settlement/compensation, and Career.lua owns session training,
offers, reserves, credits and exactly-once settlement. Reference.lua proves legal
solutions through the real simulation. Screens.lua adds menu, briefing, confirmation,
terminal and report views; Main.lua coordinates screen input. The sandbox-safe
generator bundles twelve ordered modules. No engine/runtime API or dependency changed.

Completion is checked after a full committed batch, clearing and compaction, before
funding failure. Starting waste metadata follows cells through compaction. Career
allocation is issued once, whole leftovers are uncapped, and ordinary-job scrap
persists. Successful jobs bank all liquid material; failure/abandonment caps combined
whole and fractional value at the pre-job value. Training stock is isolated and
its starter reward is granted once. Endless now refills only consumed material up
to its standard allowance and preserves all unspent material. Minimum-batch financing
is validated. The guide specifies formulas, reference solutions and tested seeds.

Career state contains plain Lua data separated from assignment state. Persistence
is session-only: there is no suitable sandboxed save API introduced in this milestone.
Reputation, purchases, cores, special materials, procedural generation, promotions,
Management Mode and custom editing remain planned. Actual local build, input replay,
GPU/export and graphical outcomes are recorded in Validation.md.


## BlockForge Milestone 02B persistence

GameStorage supplies bounded, namespaced opaque records through ScriptWorld.
The standalone host chooses the capability and per-user data root. Editor Play
and automated smoke tests run without that capability. BlockForge validates
versioned data-only career and profile records. Each acceptance checkpoint records
the settled career balance and active work order ID. Settlement and slot deletion
replace the profile atomically. Interrupted assignments restart from acceptance.
See Scripting.md and BlockForge.md for platform paths and recovery limits.


## BlockForge Milestone 02C workstation

BlockForge uses generated Noto Sans CJK SC ASCII glyph meshes and advance metrics
for text and wrapping. The authoring generator compiles a small stb raster helper.
The game draws glyphs through the existing pooled mesh entities and binds no new
engine API. Preview grids and independent frames share world coordinates. The
same layout rectangles drive control rendering and hit testing. Career offer
selection lives in screen state, with acceptance and checkpointing remaining
explicit actions. Existing save records require no migration.

## BlockForge Experimental Puzzle Pack 01

Five hand-authored work orders reuse the existing reference replays and simulator.
The developer-only picker owns attempt state and uses separate completion and
restart handling, outside Career settlement and save writes. Explicit scene
configuration tags can vary delivery, gravity, board dimensions, minimum batch
and piece size. Shipped defaults have tested reference solutions. Overrides can
invalidate those solutions.
