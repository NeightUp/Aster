# Aster projects

Select an entity in Hierarchy and choose **Duplicate entity** at the bottom of
Inspector to append and select an independent copy. This is one shared undo/redo
operation with a new UUID; redo restores that UUID. Components, transforms,
names and project-relative references are preserved, including absent components.
Global scene limits still apply, so singleton environment/settings copies fail
without altering the scene. Play, export and active gestures disable the action.
No asset files are copied; Save scene persists the authoring change.

A version-1 manifest identifies the project root (the manifest's canonical parent
directory), display name and initial scene:

```json
{
  "format": "aster.project",
  "version": 1,
  "name": "My Game",
  "startScene": "Scenes/Main.aster.json"
}
```

Open it with `AsterEditor --project path/to/Game.asterproject`, enter its path in
the editor's Project file field and choose Open, or use **Browse...** for a native
project-file picker. A project-free launch shows **New Project**, **Open Project**
and recent projects. The checked-in
`Examples/Validation.asterproject` is a working example. Choose **File > New Project**
to create a project. Enter a new directory whose parent already
exists and a display name. **Choose parent...** opens a native directory picker
and fills a new child directory; the full directory remains manually editable.
Existing directories/files are never overwritten.
If the current scene is modified, save it or explicitly select the discard option.

Picker and recent selections use the same validated project-open operation and
unsaved-change confirmation as manual paths. Canceling a picker does not alter
the project or path draft. Errors leave the current project available. Native
dialogs run synchronously on the editor thread; live-agent requests may time out
while a dialog is open, and transport workers still never access scene data.

The twelve most recently opened/created projects are stored in adjacent
`AsterEditor.recent.json`, separately from scene history and layout. Paths use
bounded UTF-8/native conversion; missing entries remain visible and are validated
when opened. Saving is atomic with external-edit detection. Invalid/conflicting
preference files produce a diagnostic and are preserved. `--no-layout` and
`--smoke` also bypass recent-project persistence for isolated testing. Native
dialogs use pinned, zlib-licensed Native File Dialog Extended only in the editor:
Windows IFileDialog, macOS AppKit and Linux GTK 3. Linux graphics/editor builds
require `libgtk-3-dev`; standalone game/runtime and headless builds do not.

Window positions and docking are remembered per development editor build in
adjacent `EditorResources/EditorLayout.json`. The bounded, versioned preference
file is independent of projects, scene history and exported games. It is saved
after layout changes and on orderly shutdown using native paths and atomic
publication. External edits/deletion are detected before replacement; this is
not a concurrent-writer lock or a power-loss durability guarantee. Invalid data
or save errors show a diagnostic and leave scene editing available, without
overwriting the rejected/conflicting file. Layouts are specific to the pinned
ImGui version. Run `AsterEditor --no-layout` for default placement without reading
or writing preferences. --smoke bypasses preferences automatically, and automated
live-agent tests use --no-layout for isolation.
The private docking format is checked against the pinned ImGui field order,
identifiers and split-tree structure, with at most 256 nodes and 32 levels.
File/Edit/View/Project/Help menus, a compact playback toolbar and a one-line
status bar surround the dockspace. Hierarchy, Viewport and Inspector occupy the
main area; Assets and Diagnostics share the lower dock. Project tools provide
manual paths and project controls when requested. Panels can be resized,
collapsed, undocked, closed and reopened from View. **View > Reset Workspace**
reopens the default panels without changing project history or the chosen scale.
Existing docking trees retain their identities while adapting to the new bounds;
Reset installs the new default arrangement if an older layout lacks the new tabs.

**View > Interface Scale** offers 75–200% presets. The graphite/cool-blue style
and font metrics are rebuilt from the base style on changes, without accumulated
size drift. Scale and panel visibility are stored in version-2 layout preferences;
version-1 docking files load with default appearance and upgrade on save. Invalid
appearance values preserve the preference file and fall back to session defaults.
Project dialogs wait for a newly exposed dock host to settle before taking modal
focus. None of these preferences belong to a scene or shipping game.

Creation writes Game.asterproject, Main.aster.json and Game.asterexport. The scene
starts with a camera at (0,0,5); the export recipe starts empty and includes the
start scene automatically. Add assets and secondary scenes to the recipe as the
game grows. The project is opened through the same validated document model,
with fresh history and no unsaved changes. Names accept valid UTF-8 up to 256
bytes and reject control characters. Errors preserve the prior session and
attempt to remove only newly owned files and the empty new directory; unexpected
files are never recursively deleted. Initialization is not a filesystem lock or
an atomic directory publication. Keep other writers away during creation.

Headless creation uses that same operation:

```sh
AsterSceneTool create-project path/to/NewGame "My Game"
```

The authenticated live command is project.create; it requires revision and
unsaved-change preconditions just like project.open. See `docs/LiveAgent.md`.

Application arguments and GUI project paths use UTF-8. On Windows, runtime,
editor and scene tool read the native Unicode command line before converting
arguments, so names outside the system ANSI code page are preserved. Filesystem
paths use explicit UTF-8/native conversion. CLI JSON output is UTF-8.
The editor bundles pinned Noto Sans CJK SC Regular for Latin/CJK text and loads
glyphs on demand. Its bytes remain owned until the ImGui context shuts down.
Scripts or emoji outside that font's coverage can still display fallback glyphs
while stored UTF-8 text and paths remain intact. The font and its license are
in adjacent EditorResources; rebuilding AsterEditor restores missing resources.

Project and scene loading validate isolated data before replacing the session.
Malformed manifests, unknown/duplicate fields, unsupported versions, oversized
files and invalid scenes preserve the current document and history. Manifests
are limited to 1 MiB; scenes use the scene format's 16 MiB limit.

Assets and startScene use UTF-8, forward-slash, project-relative paths. Absolute,
traversing, empty, control-character and Windows device-name segments are rejected.
Files must exist and canonical resolution must remain beneath the project root,
including through symlinks. These checks apply when resolving a file; an authored
mesh reference can remain unresolved until the renderer loads it.

Save scene preserves undo history and marks the current snapshot as saved. Undo
and redo update the modified indicator against that snapshot. Saving checks the
last-read file bytes and canonical target, then writes a temporary file in the
same directory tree and atomically replaces the scene. External edits require
reopening rather than silent overwrite. This detects cooperative external edits,
not simultaneous-writer races; it is not a file lock or a power-loss durability
guarantee. Project manifests themselves are not rewritten by Save scene.
On Windows, transient delete-sharing locks receive bounded retries, with the
external-edit precondition checked again before each replacement attempt.

Opening a different project or closing a modified document asks the editor user
before discarding changes. Inline tag and transform fields commit on Enter.
The graphics example is `Examples/Graphics.asterproject`. Select an entity in
Hierarchy, edit its transform or mesh reference in Inspector, and view the result
in Viewport. Right drag orbits, middle drag pans and the wheel zooms. Frame all
fits scene bounds. Reload assets discards the bounded asset cache and reimports
files. Missing/unsupported assets clear the drawn scene and report the error;
they do not silently retain an old rendering. Mesh indices address raw glTF
meshes before glTF node transforms. Instances share immutable CPU and GPU assets.

Select an entity in Hierarchy and choose Move, Rotate or Scale above the
viewport. Translation and rotation use world axes; scale uses local axes, with
a central uniform scale handle. Release commits one undo step. Escape cancels the whole
gesture and preserves redo history. Other scene edits, project opening and saving
are disabled until the drag finishes. Each operation preserves the other transform
fields. Scaling multiplies the initial signed axes by positive factors; mirroring
and zero axes are preserved. Use inspector scale fields to change signs or restore
a zero axis. There is no snap control or local/world rotation toggle yet.

The inspector shows attached components in collapsible sections. Choose Add
Component to open a draft for a missing component; its apply action commits it
through the document's validation and history. Cancel discards the draft. Tag and Transform
can be removed, and Camera can be added, edited or removed.
Camera fields use radians for vertical FOV and positive near/far planes with
far greater than near. Set camera commits the draft as one validated history
operation; invalid drafts preserve the document. Removing a physics body's
Transform is rejected until its body/collider are removed together. Runtime uses
the first authored camera in entity creation order; the editor viewport keeps
its independent navigation camera.

Click a mesh in Viewport to select it, or click empty space to clear selection.
Gizmo handles take priority over picking. Selection uses triangle geometry and
respects depth, camera clipping, culling and mirrored transforms. Mask/blended
coverage is not sampled; even fully transparent triangles can be picked.
Picking rejects queries that exceed three million
triangle tests rather than returning a partial result.

Choose **View > Assets** to reopen the dockable Assets window. Click a
folder to navigate, **Up** to return to its parent, or **Refresh** to reread the
directory. Select a file and use **Copy path** to paste its project-relative path
into an inspector asset field. Browsing does not import, modify or delete files,
or change scene history. **Instantiate prefab** applies a selected `.json` or
`.prefab` scene asset to the open authoring scene as one undoable operation,
selecting the first fresh UUID. It is disabled during play, gestures and export;
errors appear in Diagnostics. Empty prefabs do nothing. No files are changed
until normal Save. See `docs/Prefabs.md` for identity and placement details.
File byte sizes appear on hover. The browser opens on
request; its window geometry participates in normal layout preferences.

The shared listing API examines one directory at a time, with a limit of 1024
entries (including skipped entries) and 1 MiB of returned path text. Oversized or
unreadable directories report an error instead of showing partial results. It
skips symlinks, special files, invalid UTF-8 and nonportable asset paths, reporting
the skipped count. Navigation rejects traversal and symlink directories. Listings
are metadata snapshots, not a filesystem lock; normal asset validation still runs
when a component loads a file or a game is exported. Listing does not parse
file contents or establish that every listed file is a supported engine asset;
explicit prefab instantiation loads and validates the selected file.
Broader authoring polish remains pending.
