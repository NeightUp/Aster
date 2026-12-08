# Aster architecture and delivery plan

## Delivered foundation

- C++20 static `Aster` library with a public `Aster::Aster` CMake target.
- Headless scene with opaque entity identities, a default tag, arbitrary typed
  components, deterministic entity snapshots, and explicit validation errors.
- CTest behavioral suite and a runnable core validation scene.
- Debug/Release presets, optional Unix sanitizers, warnings as errors, and CI
  configuration for Windows, macOS, and Ubuntu 24.04. Configuration alone does
  not establish that those CI jobs passed.
- Optional checksum-verified portable Windows toolchain, local to the workspace.

No third-party runtime dependencies are included at this stage. No renderer,
window, GUI editor, physics, audio, Lua binding, serialization, or export pipeline
has been implemented. Names such as `Validation/Camera` in the validation scene
are entity tags, not implemented camera or mesh components.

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

## Next milestones

1. Platform and graphics bootstrap: pinned GLFW, NVRHI, GLM; Vulkan device lifecycle,
   validation layers, swapchain recreation, and clean shutdown. Establish Windows,
   Linux, and macOS Vulkan/MoltenVK checks before claiming platform support.
2. Scene data and assets: transforms, cameras, versioned scene serialization, stable
   persistent UUIDs, glTF material/mesh/texture import, and asset ownership.
3. Standalone editor: hierarchy, inspector, viewport, selection and transform gizmos,
   undo/redo, project loading, and a versioned machine-readable command interface.
   Agent commands should invoke the same operations and validation as the GUI.
4. Rendering: PBR, HDR/tonemapping, HDRI IBL, soft shadows, SSAO, and GPU regression
   scenes. Track real GPU/platform results separately from headless test results.
5. Simulation: evaluate a maintained 3D physics library, add component authoring,
   fixed-step simulation, Lua lifecycle/creation/destruction/prefab APIs, and
   miniaudio. Test callback ordering and entity deletion during updates.
6. Distribution: standalone runtime executable, validated project export, asset
   packaging and dependency/license manifests; no editor dependencies in shipping
   games. Run exported-game smoke tests on all target platforms.

Extend the validation scene for every implemented component and scripting API as
these milestones land. The full specification remains the long-term acceptance
target; this foundation is the first incremental deliverable.

## Sources and decisions

Coding conventions follow the [Hazel developer guide](https://docs.hazelengine.com/HazelForEngineers/DeveloperGuide#naming).
The requested stack is [GLFW](https://github.com/glfw/glfw),
[NVRHI](https://github.com/NVIDIA-RTX/NVRHI), [GLM](https://github.com/g-truc/glm),
[miniaudio](https://github.com/mackron/miniaudio), and Lua. Integration versions,
licenses, platform constraints, and physics selection will be documented when
each dependency is introduced, rather than adding untested dependency scaffolding.
