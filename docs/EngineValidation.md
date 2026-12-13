# Integrated validation game

`Examples/EngineValidation.asterproject` is a runnable project with every current
serialized component: Tag, Transform, Camera, MeshRenderer, Environment,
DirectionalLight, RenderSettings, RigidBody, Collider, Script and AudioSource.
It uses the shared material gallery, Poly Haven HDRI, Aster tone fixture and
sphere prefab, with retained asset provenance.
Two overlapping transparent cards sit in front of the sphere, exercising glTF
BLEND materials and compositing against opaque geometry and the HDR sky. Generate
the Aster-owned card asset with tools/GenerateTransparency.py.

`Scripts/EngineValidation.lua` exercises the public gameplay API with assertions:
entity identity/find/snapshots/create/destroy; transform defaults and writes;
all component getters/setters/removers; body shapes, properties,
linear/angular velocity and impulses, ray, sphere/body-overlap and kinematic commands;
script references; prefab spawning; audio
play/pause/resume/stop; and all keyboard/mouse/focus/cursor/scroll queries.
Lua entity equality is checked through FindEntity. Temporary entities and
prefab instances are destroyed after their checks. One visible sphere then
simulates above the floor while the script counts ticks. OnDestroy stops audio.
The first update removes the active Camera and the second restores it, exercising
runtime camera reselection without retaining a removed component.

The headless Integration.EngineValidationGame test opens the saved project
through ProjectDocument, validates its export plan and real asset imports, and
runs eight paused single steps in the shared PlaySession. It varies input
snapshots, checks the script's final tick marker, prepares resulting scene
assets and verifies the authoring document/revision remain unchanged. Dedicated
behavioral suites still cover error paths, precise input transitions, solver
outcomes and resource ownership in more detail.

GPU checks launch the same authored scene and export/extract/start its standalone
archive from an unrelated working directory. Linux CI requests Khronos validation.
These checks prove exercised API integration and successful frame submission;
the renderer's pixel tests cover radiance, depth, shadows and SSAO separately.
The macOS graphics job for 764e2b4 passed these checks on Apple's Paravirtual
device through MoltenVK. This does not establish broad physical-device support;
clean Ubuntu runtime startup also passed CI for ecf6854 with Mesa software Vulkan,
offline audio, no build tools and read-only content.

Run silently with:

```sh
AsterRuntime --scene Examples/EngineValidation.aster.json --silent-audio
```

Add --smoke for an eight-frame automated run. Without --silent-audio, the scene
plays a quiet loop through the default audio device. Editor play defaults to
offline mixing; enable Audible play while stopped for explicit device output
(see PlayMode.md). To create a standalone archive on this Windows workspace:

```powershell
./tools/Export.ps1 -Project Examples/EngineValidation.asterproject -Recipe Examples/EngineValidation.asterexport -Output build/exports/EngineValidation.zip
```

The exported game uses normal device output unless launched with --silent-audio.
The recipe includes the prefab as a secondary scene and its referenced Bounce
script, even though the integration script destroys the spawned instance before
it starts. Regenerate scene/project/recipe with
`python tools/GenerateEngineValidation.py` after regenerating the shared Input
example; the gameplay script is maintained directly.
