# Scene tooling and command protocol

`AsterSceneTool` is a headless companion to the editor document model. It is built
even with `ASTER_BUILD_GRAPHICS=OFF` and requires no display or graphics driver.

```sh
AsterSceneTool new
AsterSceneTool create-project path/to/NewGame "My Game"
AsterSceneTool validate Examples/Validation.aster.json
AsterSceneTool inspect Examples/Validation.aster.json
AsterSceneTool normalize Examples/Validation.aster.json
AsterSceneTool apply Examples/Validation.aster.json Examples/RenameCamera.commands.json
AsterSceneTool export-plan Examples/Input.asterproject Examples/Input.asterexport
```

`new`, `normalize`, and `apply` emit a complete scene document on stdout. `validate`
and `inspect` emit a version-1 `aster.result` object with `ok: true`, entity count,
and, for inspection, entity UUIDs/names/component types. Errors emit `aster.result`
with `ok: false` and an error string on stderr and exit status 1. Success exits 0.
Inspection includes every serialized component type and preserves entity creation order;
the order of names within each component list is not an API guarantee. Untagged
entities omit name. Inspection validates scene data without opening referenced
meshes, scripts or audio assets.
`create-project` writes only a new directory, then opens it through the shared
project/document model; see `docs/Projects.md` for protection and cleanup rules.
`export-plan` validates an explicit asset recipe through the shared project model
and emits a version-1 aster.export.plan object; see `docs/Export.md` for limits.
The tool reads bounded files and never modifies an input file. Review emitted
scenes before saving them; do not redirect output onto an input path because a
shell can truncate it before the tool opens it.

Command packets contain exactly `format: "aster.commands"`, integer `version: 1`,
and a `patch` array of at most 1000 RFC 6902 JSON Patch operations against the
version-1 scene document. Normal document size/depth/duplicate-key limits apply.
Use `test` operations on UUIDs or expected values before indexed edits to detect
stale scene snapshots. See `Examples/RenameCamera.commands.json` for a full packet.

`SceneDocument` in the separate `AsterEditorCore` library is the shared mutation
model for agents and the GUI. It validates an entire batch in an isolated
scene before replacing the active scene. A malformed command, failed precondition,
or invalid resulting scene leaves the current scene and history unchanged.

`Undo` and `Redo` operate on complete validated snapshots, capped at 64 entries per
direction and 64 MiB combined. Oldest snapshots are evicted when needed. New edits
clear redo; no-op edits preserve it. Successful `Load` replaces the scene and resets
history. All effective edits, loads, undo and redo invalidate scene references and
runtime Entity handles; store selection as UUID and resolve it from `GetScene()`
after each change. This correctness-first document model will be profiled before
introducing more granular history or incremental scene mutation.

`BeginTransaction` groups validated `Apply` updates into a preview gesture.
`CommitTransaction` creates one undo entry if the final scene differs from the
baseline; `CancelTransaction` restores the baseline and preserves redo. No-op
gestures also preserve redo. Nested transactions, Load, Undo, Redo and project
open/save are rejected during an active gesture. The baseline adds at most one
scene snapshot (16 MiB) beyond the history budget. Preview updates and cancellation
invalidate scene references and runtime handles just like ordinary edits.

The standalone GUI uses the same model for inspector edits and transform gizmos.
The CLI remains file-based. The running editor also exposes opt-in authenticated
commands documented in `docs/LiveAgent.md`. CLI game export is documented in
`docs/Export.md`; `AsterSceneTool check-game <package-root>` validates packaged
metadata and scene data without launching a game.
