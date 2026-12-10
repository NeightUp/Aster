# Aster projects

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

Open it with `AsterEditor --project path/to/Game.asterproject`, or enter its path in
the editor's Project file field and choose Open. The checked-in
`Examples/Validation.asterproject` is a working example. Choose New project in
the Scene panel to create a project. Enter a new directory whose parent already
exists and a display name. Existing directories/files are never overwritten.
If the current scene is modified, save it or explicitly select the discard option.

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

Select an entity in Hierarchy and choose Translate, Rotate or Scale above the
viewport. Translation and rotation use world axes; scale uses local axes, with
a central uniform scale handle. Release commits one undo step. Escape cancels the whole
gesture and preserves redo history. Other scene edits, project opening and saving
are disabled until the drag finishes. Each operation preserves the other transform
fields. Scaling multiplies the initial signed axes by positive factors; mirroring
and zero axes are preserved. Use inspector scale fields to change signs or restore
a zero axis. There is no snap control or local/world rotation toggle yet.

The inspector can add/remove Tag and Transform and add/edit/remove Camera.
Camera fields use radians for vertical FOV and positive near/far planes with
far greater than near. Set camera commits the draft as one validated history
operation; invalid drafts preserve the document. Removing a physics body's
Transform is rejected until its body/collider are removed together. Runtime uses
the first authored camera in entity creation order; the editor viewport keeps
its independent navigation camera.

Click a mesh in Viewport to select it, or click empty space to clear selection.
Gizmo handles take priority over picking. Selection uses triangle geometry and
respects depth, camera clipping, culling and mirrored transforms. Alpha-mask
texel holes are not sampled. Picking rejects queries that exceed three million
triangle tests rather than returning a partial result.

Layout persistence, an asset browser and export UI remain pending.
