# Audio clips and mixing

The headless engine privately integrates miniaudio 0.11.26 at commit
`877ea4a7c2601c7b0f2a44e83dfac42e6470fea6`, using its MIT No Attribution license.
No audio device is opened by default. Optional playback uses the platform's
default device; unavailable hardware reports an error, with no silent null-device
fallback. Offline mixing uses the same sound graph and requires no driver.

`AudioClip` owns immutable stereo float PCM at 48000 Hz. FromPCM copies caller
samples; Decode converts built-in WAV/FLAC/MP3 formats to that representation.
Encoded input is bounded to 64 MiB and decoded duration to 120 seconds. Samples
must be finite and within +/-16. LoadAudioClip resolves paths beneath the supplied
project root and detects truncated/growing files. PCM samples cannot be mutated
through the public API, so active sounds safely borrow their clip's buffer.
Streaming and long music assets remain pending.

`AudioEngine` defaults to Offline output; Device output explicitly opens hardware.
Play returns an opaque voice tied to that engine's non-reused process identity.
An engine supports 256 voices and retains at most 256 MiB of distinct clip data.
Repeated voices share one immutable clip. Volume is [0,4], with optional looping
and spatial playback. Positions stay within +/-1000000. The listener uses
right-handed +Y-up/-Z-forward coordinates and validated forward/up vectors.

Pause/Resume preserve the cursor; Stop removes the voice. Commands reject stale,
foreign or default voices, while IsPlaying returns false for them. Finished
oneshots remain queryable until CollectFinished or the next Play collects them.
Offline Render takes interleaved stereo output, at most one second per call.
SetOutputPaused controls the whole output without changing individual voices.
Device output stops/starts its mixing device; offline Render writes silence
without advancing the sound graph. IsPlaying still reports the logical voice
state, so a master pause does not turn an individually playing voice into an
individually paused voice. Construction can start paused, preventing a device
from briefly running before its first pause request. IsOutputPaused reports this
master state. A failed device transition reports an error before changing it.
Control methods are single-threaded; miniaudio owns any internal device thread,
which never accesses scene data. Destroying an engine removes sounds before
their data sources/clips and then closes the device.

The integration builds one miniaudio C implementation with resource-manager,
encoding, signal-generation and null backends disabled. Owned clips handle
synchronous loading and lifetime. Built-in decoding and device backends remain
available without third-party audio SDKs. Device-free tests cover stereo and
mono/resampling fixtures, mixing, loops, volume, pause/resume, spatial panning,
listener validation, voice limits and ownership. The core validation scene also
mixes PCM. Fixtures are Aster-authored 440 Hz tones, reproducible with
`tools/GenerateAudioFixtures.py`.

`AudioSource` components contain a root-relative `asset`, finite `volume` in
[0,4], and boolean `loop`, `spatial`, `autoPlay`. Defaults are volume 1, no loop,
spatial enabled and auto-play enabled. A scene allows 256 sources. Optional entity
transforms provide source position; rotation/scale do not aim or size a source.
The component uses shared scene validation, inspector/agent history and persistence,
and is preserved by prefab spawning. The editor authors audio without playing it;
isolated play can explicitly opt into device preview as described in PlayMode.md.

`AudioWorld` binds a scene that must outlive it and a fixed project root. It loads
at most 16 clips / 256 MiB, sharing canonical files. Synchronize preflights all
definitions/files before changing voices; successful cache loads may remain after
a later load failure. Invalid inputs can be repaired and retried. Allocation or
backend errors during synchronization mutations fault the world; recreate it after
repair. Recreating the world also reloads changed files. The device is lazy, so
scenes without sources open no hardware. Default output remains Offline.
The world caches SetOutputPaused even before an engine exists, and applies it
when lazily constructing that engine. SilenceOnFault releases voices/device
without throwing and rejects further audio commands; recreate the world to
recover. Scene data and cached clips remain owned until normal destruction.

New sources start according to autoPlay; disabled auto-play creates a paused
voice. Position and volume edits preserve the cursor. Asset, loop, spatial,
auto-play or entity-identity changes rebuild the voice. Completed/stopped sources
do not restart every synchronization. Play restarts from the beginning; Pause
and Resume preserve an existing cursor, and Resume does nothing once Stop or
completion has removed the voice. Commands synchronize scene edits first and
reject stale/foreign entities. An initial Stop/Pause does not briefly auto-play
that source while preparing it. Listener configuration is validated/cached before
a device exists. Scene data never crosses into the device mixing thread.

Lua entities expose PlayAudio, StopAudio, PauseAudio, ResumeAudio and IsAudioPlaying
inside lifecycle callbacks. The audio world must outlive ScriptWorld and bind the
same scene. Runtime synchronizes source positions after scripts/physics and uses
the authored or fitted camera as listener. Normal runtime uses device output only
when a source appears. `--silent-audio` mixes/discards exactly 800 stereo frames
per 60-Hz tick and reports a peak, providing a device-free integration path.

`AsterRuntime --smoke --silent-audio --scene Examples/Audio.aster.json` exercises
Lua play/pause/resume/stop without speakers. Omitting silent mode uses hardware;
the example emits a brief tone near startup. The approved Windows default-device
check completed successfully, and the user confirmed hearing it. The user also
confirmed the editor's opt-in quiet tone playback, pause, resume and stop. Other audio
devices/platforms remain unverified; offline passes alone do not establish their
hardware compatibility. Streaming, effects and additional listener policies remain
future work.
