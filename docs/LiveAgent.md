# Live editor agent API

The editor exposes an opt-in version-1 HTTP command endpoint. It uses the same
validated scene document, project saving and history as the GUI. Network workers
queue requests; only the editor thread reads or changes scene/editor state.
The runtime executable contains no agent server or GUI dependencies.

Transport tests also build with ASTER_BUILD_GRAPHICS=OFF when BUILD_TESTING is
enabled. The sanitized preset now instruments both the transport adapter and its
pinned HTTP implementation; the 55-test Linux sanitizer job passed for 16f80ee. These checks require
no window/GPU and cover memory/undefined behavior, not thread-sanitizer analysis.
For diagnostic runs, AgentEditorSmoke.py accepts --debugger with an absolute
LLDB executable path. It attaches after the native editor publishes its endpoint,
captures crash backtraces, preserves the native exit status, and redacts tokens
from bounded logs. The harness also waits for native output readers to finish and
rejects NVRHI/Vulkan/graphics-cleanup diagnostics even if the process returned zero.
A separate bounded diagnostic list survives eviction from the general log tail;
benign OS/debugger notices remain allowed. Normal runs use no debugger. A later
intermittent Windows editor shutdown failure is also tracked in Validation.md.
The separate Linux thread-sanitized transport/export checks and deliberate-race
probe passed hosted CI for 4277e3e. Twenty further normal Windows live-editor
edit/export/close repetitions passed without reproducing the shutdown failure.
Shutdown coverage also holds all four workers at the owner-thread handoff and
alternates explicit stop with server destruction across eight rounds. Waiting
clients must receive shutdown responses, pending jobs must drain, and repeated
stop/pump-after-stop must not execute commands. Another 32 rounds stop an idle
listener immediately after startup or while it sleeps. Windows LLDB subsequently
captured a transport crash in WSAPoll during concurrent listening-socket close.
Shutdown now signals the listener and closes that socket only between its poll
calls, then joins it before final cleanup. Idle/enqueue callbacks preserve the
four-worker/eight-socket queue limits; keep-alive parking remains disabled.
See Validation.md for actual follow-up results and the distinct limits of the
earlier editor crash evidence.

## Start and connect

Generate a fresh 256-bit token with `secrets.token_hex(32)` in the controlling
Python process. Pass it to the editor in the `ASTER_AGENT_TOKEN` environment
variable, then launch:

```sh
AsterEditor --project Examples/Graphics.asterproject --agent-port 0
```

Port 0 selects an available port. The editor writes a version-1
`aster.agent.endpoint` JSON event to stderr with the URL, such as
`http://127.0.0.1:12345/v1/command`. It never prints the token. The controlling
process retains the token and sends `Authorization: Bearer TOKEN` on each POST.
The server is disabled unless `--agent-port` is supplied. It binds only IPv4
loopback, rejects Origin headers and unexpected Host headers, and accepts
uncompressed `application/json`. Tokens are supplied by the caller; persistent
authentication/session files are not created.

`tools/EditorAgent.py` is a standard-library client. Give the client the same
token environment and the URL from the endpoint event:

```sh
python tools/EditorAgent.py --url http://127.0.0.1:12345/v1/command scene.get
python tools/EditorAgent.py --url http://127.0.0.1:12345/v1/command --revision REVISION --params-file edit.json scene.apply
```

The helper disables proxies and redirects, bounds messages and rejects duplicate
JSON keys. `Tests/AgentEditorSmoke.py` demonstrates launching an editor with a
fresh private token and controlling its complete inspect/edit/save/close flow.

## Requests and responses

Every request contains exactly these fields:

```json
{
  "version": 1,
  "id": "caller-generated-correlation-id",
  "method": "scene.get",
  "params": {}
}
```

The string ID is nonempty and at most 128 bytes. Success responses contain
`version`, `id`, `ok: true`, and `result`. Command errors contain `ok: false` and
`error: {"code": "...", "message": "..."}`. Invalid envelopes may have a null ID.
Transport errors have a null ID and an error code, with an HTTP error status.
Application responses use HTTP 200; check `ok` as well as HTTP status.

`scene.get` returns the complete scene plus its ephemeral UUID revision token.
`editor.status` returns revision, busy/modified/history flags, selection, available
methods and project name/manifest/root/startScene information. Other mutation methods
require `expectedRevision` in params. A mismatch returns
`stale_revision` without executing the command. Revisions change on effective
edits, load, undo, redo and gesture cancellation; no-op edits preserve them.
Revisions are document identities, not authentication secrets or saved scene data.

| Method | Parameters beyond expectedRevision | Result / behavior |
| --- | --- | --- |
| `editor.status` | None; no revision required | Current editor/document status |
| `assets.list` | Optional `directory` string; no revision required | Project-relative directory, sorted entries (`path`, `directory`, `bytes`), `skipped` count and current revision |
| `scene.get` | None; no revision required | Scene, revision and busy flag |
| `scene.apply` | `commands` | Apply a version-1 `aster.commands` object atomically; return changed/revision |
| `scene.undo`, `scene.redo` | None | Shared GUI history; return changed/revision |
| `editor.select` | `entity`: UUID string or null | Select an existing entity or clear selection |
| `entity.duplicate` | `entity`: existing UUID string | Append a copy with a fresh UUID as one history entry; select and return its `entity` UUID and current revision |
| `project.open` | `path`; optional `discardChanges` | Open a validated project; clear selection |
| `project.create` | `path` (new directory), `name`; optional `discardChanges` | Create/open a validated starter project; clear selection |
| `project.save` | None | Save the active scene with external-edit detection |
| `prefab.instantiate` | `asset`: project-relative prefab path; optional three-number `offset` | Append fresh UUIDs in one undoable edit; select/return created entities |
| `export.plan` | `recipe`: version-1 `aster.export` object; no revision required | Read-only validated file/scene lists, content byte count and current revision |
| `export.status` | None; no revision required | Job ID, state, output, message and authoring revision |
| `export.start` | `recipePath`, `outputPath`; optional string `bundleIdentifier`, `bundleVersion` | Start packaging a saved project; relative paths start at the project root; bundle fields configure supported macOS SDKs |
| `export.cancel` | `expectedJobID` | Request cancellation of that job; terminal jobs are unchanged |
| `viewport.frame` | None | Refresh assets and frame scene bounds |
| `viewport.status` | None; no revision required | Requested `mode`, `active` camera (`editor`/`scene`) and document revision |
| `viewport.capture` | Optional integer `maxEdge` in [1,1024]; no revision required | Owned image of the last rendered viewport frame, bounded without upscaling |
| `viewport.camera` | `mode`: `editor` or `scene` | Select the view camera, including during play; missing authored cameras fall back to `editor` |
| `viewport.navigate` | Optional `orbit`: two numbers, `pan`: two numbers, `zoom`: number | Apply GUI-equivalent orbit/pan/wheel deltas; return requested/active camera modes and authoring revision |
| `assets.reload` | None | Clear the asset cache for reimport |
| `editor.close` | Optional `discardChanges` | Close after responding |
| `play.status` | None; no revision required | State, tick count, authoring revision and playRevision |
| `play.get` | None; no revision required | Play status plus simulation scene, or null when stopped |
| `play.start`, `play.pause`, `play.resume`, `play.step`, `play.stop` | `expectedPlayRevision` | Shared editor play controls |
| `play.input_step` | `expectedPlayRevision`, `input` snapshot | Advance exactly one paused tick with explicit gameplay input |

`project.open`, `project.create` and `editor.close` reject modified scenes unless `discardChanges`
is explicitly true. Agent mutations return `busy` during a GUI gesture; reads can
inspect its current preview. Unknown methods/fields and malformed parameters are
rejected. Use JSON Patch `test` operations on entity UUIDs before indexed edits.
IDs correlate responses; they do not provide a persistent deduplication journal.

Prefab instantiation requires an open project and current `expectedRevision`,
and rejects play, gestures and exports. It uses ProjectDocument's rooted loader,
combined-scene validation and shared document history. Results contain creation-ordered
`entities` UUID strings and the resulting `revision`. Empty prefabs return no
entities and preserve revision/selection/history. Source files are never written;
save the edited scene explicitly. Asset references remain project-root-relative,
and the offset translates all created positions. See `docs/Prefabs.md`.

Play commands require both the current authoring `expectedRevision` and the
`expectedPlayRevision` returned by play.status. A mismatch in the latter returns
`stale_play_revision` without running the control. This prevents replaying a
single-step request after a lost response. Play revisions change on control
transitions, single steps and faults, while automatic running ticks leave them
stable. A repeated pause/resume/stop that changes nothing preserves the revision.
Read play.get while paused for a stable simulation snapshot. scene.get always
returns the authoring document. Authoring mutations return busy during play;
stop play before opening/saving projects, changing selection through the agent,
reloading assets or closing the editor. Play controls also reject active gestures.
Simulation changes never enter authoring history. See `docs/PlayMode.md` for
offline audio, input routing and lifecycle limitations.

`play.start` also accepts optional boolean `audible`, default false. Agent starts
always request silent/offline output unless explicitly opting in, independently
of the GUI's previous choice. True selects the default device lazily when a source
appears; a host without the audio-start adapter returns `unavailable`. Other play
methods reject this parameter. All normal revision/busy guards still apply.
Play status/results include `audioOutput`: `none` when stopped, otherwise the
selected `offline` or `device` mode. This is configuration, not proof of audible
output or a currently open device. Pause/Resume/Stop use the same master output
controls as the GUI; paused input steps keep device audio suspended.

`play.input_step` is advertised only with its play-input adapter. It requires
both current `expectedRevision` and `expectedPlayRevision`, rejects GUI gestures
and exports, and returns `busy` unless play is paused. A successful tick changes
the play revision, so replaying the old request is rejected. Script faults use
the normal faulted session/revision behavior. The authoring document is untouched.

The `input` object is a complete, independent snapshot for this tick. Omitted
buttons are up, cursor/scroll default to zero, and focus defaults to true.
Optional fields:

| Field | Meaning and bounds |
| --- | --- |
| `heldKeys` | Unique supported key names, at most the number of supported keys; held without press edges |
| `heldMouse` | Unique supported mouse names, at most eight; held without press edges |
| `keys` | Up to 128 ordered `{ "name": "Right", "down": true }` key events |
| `mouse` | Up to 32 ordered `{ "name": "Left", "down": true }` mouse events |
| `cursor` | Two finite numbers within +/-1e9, using the scripting input coordinate convention |
| `scroll` | Two finite offsets within +/-10000 |
| `focused` | Boolean applied after events; false releases held buttons and clears press edges/scroll |

Names match the case-sensitive `Aster.Input` API documented in Scripting.md.
Unknown fields/names and malformed values are rejected before simulation runs.
Held buttons are established first, then edges cleared, then events applied in
array order. A press followed by release in one tick preserves both edges.
For example, this input taps Space without leaving it held:

```json
{"keys":[{"name":"Space","down":true},{"name":"Space","down":false}]}
```

This sends values only to the paused gameplay tick. It does not inject desktop
events, require viewport focus or retain a held key between requests. Repeat a
name in `heldKeys` on subsequent ticks to keep it held without retriggering a
press. The borrowed physical input service is restored even if gameplay faults;
the supplied snapshot is neither retained nor consumed. Ordinary GUI stepping
and running play continue to use physical input. Capture the viewport after
stepping to inspect the resulting game image.

Entity duplication uses the shared SceneDocument operation and requires the
current authoring revision. It rejects play, exports and GUI gestures. The source
must be an existing UUID; malformed values return `invalid_params`, missing
entities return `not_found`. The copy keeps the source name, transforms, asset
references and all serialized components, with a fresh UUID in creation order.
It is an independent copy, without prefab links or remapping of UUID strings
inside scripts. Combined budgets still apply: copying an environment or render
settings singleton is rejected, without silently removing its components.
Failure preserves scene/revision/history/selection. Success is one undoable edit;
redo restores the same copy UUID and selection rebinds by that UUID. No asset
files are written; save the scene explicitly to persist the edit.

Viewport camera selection is ephemeral view state, available only when the
editor supplies its camera adapter. Mutations require expectedRevision and reject
GUI gestures/active exports, but are allowed during play without changing play
state. They preserve document revision/history. Status reports requested and
active modes separately for missing-camera fallback. Frame all returns to the
editor camera. Scene camera selection uses the current visible scene, including
the isolated play clone, and refreshes copied values on scene replacement.

`viewport.navigate` is advertised when the host supplies its navigation adapter.
It requires `expectedRevision`, rejects gestures/exports, and is available during
play without advancing simulation or changing document/history/selection. Omitted
deltas are zero. Orbit and pan use GUI pixel deltas, each coordinate in
[-10000,10000]; zoom uses wheel units in [-10,10]. Values must be finite numbers,
not booleans. Positive horizontal orbit rotates the view right; positive pan moves
the camera left/up, and positive zoom moves closer. Pitch/distance retain the GUI
clamps. Invalid or out-of-range movement preserves the entire view. Authored
camera preview ignores valid navigation, retaining its saved editor orbit; switch
to `editor` mode to navigate. A missing authored camera uses the navigable editor
fallback while reporting requested `scene` mode. No desktop events are injected.
Captures reflect the last completed frame, so a navigation result can precede the
next rendered image, especially while minimized.

```json
{"expectedRevision":"REVISION","orbit":[30,-10],"pan":[0,0],"zoom":1}
```

Viewport capture is advertised only with a GPU capture adapter. It reads the
last completed viewport display image on the editor thread, including the
tone/exposure transform, excluding editor UI and gizmos. The result contains
`format: "aster.viewport.image"`, `version: 1`, `width`, `height`,
`pixelFormat: "rgba8"`, `origin: "top-left"`, `encoding: "base64"`, `data` and
the authoring `revision`. Decode data into exactly width * height * 4 bytes.
`maxEdge` defaults to 1024; nearest sampling preserves aspect to whole pixels,
keeps each dimension at least one and never enlarges the image. Encoded data is
under 6 MiB at the maximum size. Readback temporarily stages the source viewport
(at most 4096 * 4096 RGBA8 pixels); GPU synchronization can delay a response.
If no frame has rendered, the command returns `operation_failed`; retry after
the viewport renders.

Capture is read-only and available during gestures, exports and play. It does
not resize/navigate the visible viewport or edit document/history. It reports
the last rendered image, which can remain unchanged while a window is minimized,
and is not an atomic snapshot with a separate scene/play read. Pause play before
comparing captured pixels with a stable simulation snapshot.

The client can validate and save a capture as a PNG using only Python's standard
library, without printing its base64 payload:

```powershell
py tools/EditorAgent.py --url http://127.0.0.1:PORT/v1/command --params '{"maxEdge":512}' --capture-output Preview.png viewport.capture
```

The destination's parent must exist; an existing file is refused. The client
chooses and writes this path locally; the server accepts no capture output path.

`export.plan` shares the CLI/GUI export planner. It requires an open saved project,
returns `unsaved_changes` for modified scenes and `busy` during play/GUI gestures.
It validates asset files without running Lua or opening an audio device, and
preserves selection, document revision and undo history. The result is a
point-in-time preview, not an archive or a filesystem snapshot. Packaging still
revalidates staged content; see `docs/Export.md`. Large projects can exceed the
transport's execution deadline; a read-only preview can safely be retried.

Export job methods are advertised only when development export tools are
available. Start/cancel require `expectedRevision`; cancellation additionally
requires the ID returned by export.status, rejecting a different ID with
`stale_export_job`. Start returns promptly after preflight; poll export.status
until `succeeded`, `failed` or `cancelled`. There is one active job, whose worker
receives only owned file paths/configuration. Authoring writes, play controls and
additional exports return busy while it runs. Reads and export.cancel remain
available. Export state is independent of the document revision and undo history.
Cancellation can race successful publication: a published archive is reported as
succeeded and is not deleted. A terminal cancellation is idempotent. On a lost
start response, inspect status/output before retrying; the destination is never
overwritten. The endpoint cannot choose executables or tool configuration.

## Bounds and timeout handling

Requests are limited to 16 MiB including their envelope; responses to 16 MiB plus
64 KiB. The transport has four workers, a bounded socket queue, up to eight queued
commands and a 32 MiB command-body queue budget. Header/body reading and writing
have timeouts. The default command deadline is five seconds.

`timeout_not_executed` means a pending command was cancelled and cannot run later.
`execution_status_unknown` means execution started before the response deadline;
it may already have completed. Read the current scene/status and resynchronize
before sending another mutation. Do not blindly retry writes after timeouts,
connection loss or unexpected transport failures after submission.
Queue saturation/shutdown returns HTTP 503. This is a local
trusted-agent interface; project paths intentionally grant control of the projects
opened by that agent. Remote hosting and browser CORS access are not supported.

Transport regression checks hold all four workers at the owner-thread handoff,
dispatch distinct requests, check response ownership and verify that a failed
handler does not prevent later requests. Idle and busy shutdown coverage tests
listener ownership and waiting-response cleanup; see Validation.md for the
Windows crash diagnosis and subsequent checks.

Project creation requires an existing parent and refuses existing destination
directories or files. It writes a starter camera scene, project manifest and
export recipe through ProjectDocument; see `docs/Projects.md`.
Live-endpoint export uses the bounded background job methods above. Viewport
images use the read-only capture method; full-editor/window capture is not exposed.
CLI game export is available through the tools documented in `docs/Export.md`.

## Shutdown-output regression check

AgentOutputDiagnostics.py runs the full real-editor scenario twice and appends
one controlled stderr line after native EOF. It requires an actual native exit
code of zero in both cases: only the exact injected graphics-cleanup diagnostic
may produce the expected harness failure; any additional diagnostic fails the
probe. A benign native notice must pass. It intercepts only the selected editor process,
leaving the PNG-client subprocess unchanged, and restores Python process/argument
state after each case. Redacted case logs remain in private scratch directories.
Editor.AgentOutputDiagnostics is an explicit GPU/GUI CTest; Linux strict-Khronos
and macOS CI also invoke the probe directly. This tests the harness failure path,
not an engine fault or a reproduction of the historical shutdown crash.
