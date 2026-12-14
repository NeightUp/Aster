# Isolated editor play mode

Play clones the current validated SceneDocument, preserving persistent UUIDs while
creating independent process-local entity handles. Lua, physics and audio control
run on the editor thread against that clone. Audio defaults to device-free mixing;
Audible play explicitly selects the default output device. The authoring document, revision,
undo/redo history and saved scene remain unchanged. Stop discards the clone.
There is no apply-play-changes operation.

The compact playback toolbar provides Play/Resume, Pause, Step and Stop. The
Play control becomes Resume while paused. F5 starts/resumes, F6 pauses/resumes,
and Shift+F5 stops when text editing and gameplay capture are inactive. Escape
first releases gameplay capture. Pause clears pending
clock debt; Step advances exactly one 1/60-second tick while paused. Resume does
not catch up time spent paused. Running catch-up retains the clock's eight-tick
limit and dropped-time reporting. Scripts run before physics, then audio sources
synchronize and, in silent mode, mix/discard 800 stereo frames. The first authored
camera supplies the audio listener; without one it stays at the origin.

Enable **Audible play** while stopped, then choose Play to preview through the
default device. The choice is session state, not a scene/project edit, and cannot
change during a play session. Device creation remains lazy until a source appears;
unavailable hardware faults play with an error instead of silently falling back.
Device audio advances on the backend mixing thread in real time, as in runtime.
Pause stops its master output without rewriting individual source states or
advancing playheads. Step while paused updates simulation/source commands but
keeps device output paused; Resume continues it. Silent single-step still mixes
exactly one tick. Stop pauses output before OnDestroy and releases the device
even if cleanup callbacks fail. A device-mode simulation fault releases output
immediately; subsequent audio cleanup commands can reject that faulted audio
world, while Stop still attempts all script cleanup and discards the clone.

Automated tests remain silent. Device preview and pause/resume/stop audibility
require a physical hearing check; see Validation.md for observed results.

Hierarchy, inspector and viewport show the simulation clone. Authoring edits,
project open/save, undo/redo and gizmos are disabled during play; navigation and
selection remain available. The viewport starts with its independent editor
camera. View… > Scene camera preview previews the first authored camera, refreshed
from owned value snapshots as the scene changes. The viewport aspect determines
projection; orbit/pan/zoom leave the saved editor camera unchanged while a scene
camera is active. With no camera it falls back to the editor view and shows that
state. Frame all selects and frames the editor camera. The choice is session
view state and creates no scene edit/history entry. It is available during play
and edit mode; scene replacement/removal cannot retain component references.
Click the viewport image while running to capture gameplay keyboard/mouse input.
A blue capture hint explains how to release it. Capture persists when the pointer
moves away from the image; ImGui keyboard navigation is disabled while gameplay
owns input. Escape or clicking outside the image releases it, as do application
focus loss, pause/stop/fault and a hidden viewport. Refocusing the application or
resuming play does not silently recapture: click the game again. The activation
click is consumed; subsequent captured clicks reach gameplay. Held controls are
released through the existing input accumulator and pending uncaptured presses
are discarded. Editor orbit/pan/zoom and viewport picking are suspended during
capture; the hierarchy remains available after release. Returning to edit mode
restores authoring data; selection stays a UUID rather than an expired handle.

Script or simulation failure faults the session and leaves its clone available
for inspection. Stop still discards it, even if OnDestroy reports an error.
Start validates/copies the document and constructs adapters before publishing the
session. Lua modules and audio files load on their first simulation use; failures
therefore can appear on the first tick. All created script instances receive the
normal explicit Stop cleanup attempt. Destruction without Stop releases resources
without running Lua callbacks.

`PlaySession` lives in headless AsterEditorCore. SceneDocument is needed only when
starting; optional input must outlive the session. Start accepts an AudioOutput
mode after that input argument, defaulting to Offline. GetAudioOutput reports the
selected mode (Offline when stopped). GetScene pointers expire on
Stop/destruction. Calls are single-threaded. The API also exposes a control
revision, changing on start/pause/resume/single-step/stop/fault. Automatic running
ticks leave that revision stable so a pause request does not race the clock.
Inspect tick counts or pause before requiring a stable simulation snapshot.

Live agents use the same session through the commands in `docs/LiveAgent.md`.
They can step one paused tick from an explicit input snapshot, including short
press/release pairs, held buttons, cursor, scroll and focus. This requires the
input service supplied to Start. The snapshot is copied for that tick and the
service restored on success or fault; no desktop events are injected and no
synthetic held state leaks into later physical input. Both document and play
revision preconditions guard live requests.
Behavioral tests cover scene isolation, fixed timing, input consumption, physics,
offline audio, invalid state transitions, script faults and cleanup. A real
editor integration test covers controls, stale single-step rejection and preserved
authoring data. Platform and GPU outcomes are tracked in `docs/Validation.md`.
