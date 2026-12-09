# Aster scene format, version 1

Scenes are UTF-8 JSON documents with `format: "aster.scene"`, integer `version: 1`,
and an `entities` array in creation order. Each entity has a canonical `id` UUID
string and a `components` object. See `Examples/Validation.aster.json`.

Supported components are `Tag` (`name` string), `Transform` (`position` and `scale`
three-number arrays, `rotation` quaternion array in **w, x, y, z** order), and
`Camera` (`verticalFov` in radians, `near`, `far`). Components are optional, including
Tag; names can be empty or duplicate. Entity UUIDs must be non-nil and unique in
the scene. Identical UUIDs in separately loaded scenes are allowed; process-local
Entity handles still cannot cross scene boundaries.

The runtime selects the first Camera in entity creation order. Selection is
resolved again after gameplay changes and for the audio listener; removing a
camera or destroying its entity can select the next camera. A missing Transform
means identity. With no cameras, the runtime keeps its last camera values (or
the initial fitted inspection camera) until one becomes available. Selection
snapshots copy values and never retain component references across callbacks.

`MeshRenderer` contains `asset` (a project-relative path with forward slashes) and
`mesh` (a uint32 integer index into that model). Empty, absolute, drive-qualified,
backslash-containing, dot, or traversing path segments are rejected. Scene loading
does not perform asset I/O; project resolution validates referenced files later.

`Environment` contains `asset` (a project-relative Radiance HDR path), `intensity`
(finite float in [0,10000]) and `rotation` (finite radians about +Y, right-handed).
A scene may contain at most one environment, including zero-intensity entries.
Its entity transform does not affect distant illumination. Serialization and
loading reject duplicate environments; project resolution validates file content.
The inspector and generic scene commands share validation/history for these fields.

`DirectionalLight` contains `color` (three linear RGB floats in [0,1]) and
`intensity` (finite float in [0,1000000]). Up to four lights are supported, including
zero-intensity entries. Entity rotation aims local -Z along light travel; without
a Transform the light travels along world -Z. Position and scale do not affect it.
The renderer sums their direct PBR contribution before tone mapping. Scenes with
no authored lights retain the inspection key light; an explicit intensity of zero
disables that key. Each light uses a filtered directional shadow map; see
`docs/Shadows.md` for the current scene-scale and filter limits. Inspector and agent edits
share scene validation and undo history.

`RenderSettings` is an optional scene-wide component with `exposure` (finite
photographic stops in [-16,16]), `shadows` (boolean), and `ambientOcclusion`.
The latter contains `enabled` (boolean), `radius` ([0.001,10000] world units),
`bias` ([0,radius]) and `strength` ([0,4]). Numbers must be finite even when a
feature is disabled. A scene may contain at most one settings component; entity
transforms do not affect it. Removing it restores exposure 0, enabled shadows,
and enabled SSAO with radius 0.5, bias 0.02 and strength 1. Strength zero skips
SSAO work and restores full screen visibility. Disabled shadows skip shadow
passes. Exposure applies to the complete HDR scene before editor UI composition.
The inspector and agent commands share validation, history and persistence.

`RigidBody` and `Collider` require each other and a `Transform` on the same entity.
Their strict fields, motion types, shape dimensions, scaling rules and scene body
limit are specified in `docs/Physics.md`. All three components must be added
together in a single command transaction when authoring a new physics entity.

`Script` contains `asset`, a project-relative Lua text source path. Runtime gives
each entity its own module state; the editor stores the reference without running
it. Source loading and lifecycle limits are documented in `docs/Scripting.md`.

`AudioSource` contains `asset` (root-relative audio path), `volume` ([0,4]) and
boolean `loop`, `spatial`, `autoPlay`. Up to 256 sources are accepted. Transform
position supplies spatial placement; without a transform it is the origin.
Positions must be within +/-1000000. Scene loading validates these fields without
opening audio files or devices. See `docs/Audio.md` for runtime/cache behavior.

Prefabs reuse this schema with a smaller per-asset entity limit. Instantiation
creates fresh identities and validates the combined scene; see `docs/Prefabs.md`.

Generated UUIDs use random version-4/variant bits, are unrelated to process-local
handles, and are not security tokens. UUID parsing accepts upper/lowercase hex;
writing uses canonical lowercase. UUID metadata is immutable during an entity's
lifetime. Destroying an entity removes its UUID lookup. Restoring the same UUID
creates a fresh runtime handle, leaving old handles stale.

The serializer validates numeric ranges and component semantics, rejects unknown
fields/components and duplicate JSON keys, and refuses to save scene components
without a codec. This avoids silent data loss as formats evolve. Limits are
16 MiB per document, 100,000 entities, and JSON nesting depth 64. Numbers must fit
finite float values. Quaternion rotations must have nonzero finite length. Camera
projection constraints match `CameraComponent::GetProjection`.

`SceneSerializer::Deserialize` returns a newly owned scene. Replace the active
`unique_ptr<Scene>` only after a successful return; exceptions leave the previous
scene untouched. Serialization is deterministic for an unchanged scene. Schema
migrations and additional codecs will be explicit changes as new systems arrive.
