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

Scene audio components, asset caching, Lua controls, runtime playback integration
and actual speaker/platform validation remain pending. Offline passes establish
mixing behavior, not audible output or hardware compatibility.
