# Prefab spawning

A prefab is an ordinary version-1 scene JSON asset with at most 1024 entities.
It uses the scene component codecs and validation. Asset references are relative
to the destination project root, including scripts and models, rather than the
prefab file's directory. No editor dependencies are required.

`LoadPrefab(root, asset)` reads a root-confined file of at most 16 MiB into an
isolated scene. `InstantiatePrefab(destination, source, offset)` assigns fresh
UUIDs and adds entities in source creation order. Offset translates each position;
an absent transform is added when the offset is nonzero. There is no parent
hierarchy, override tracking, rotation/scale placement, or remapping of UUID
strings embedded in Lua source.

The combined scene validates before destination mutation. Environment/settings
uniqueness, light/body/script counts, physics constraints and document bounds all
apply. Both scenes must contain serializable components. The copy adapter rejects
future codecs it does not support rather than silently dropping their components.
Component-allocation failures roll back all new entities. Existing entities,
handles and component references remain valid; failed creation may consume
process-local identities, which are never reused. The source may also be the
destination: instantiation uses a prepared snapshot.

Lua exposes `Aster.SpawnPrefab(asset, x,y,z)`, or `Aster.SpawnPrefab(asset)` for
zero offset, returning a creation-ordered array of handles:

```lua
local spawned = Aster.SpawnPrefab("Prefabs/Sphere.aster.json", 0, 3, 0)
spawned[1]:SetName("Ball")
```

Calls require a lifecycle callback and host prefab provider. Runtime supplies
the confined loader; embedders supply an owned-scene provider as ScriptWorld's
fourth constructor argument. Providers must not mutate or reenter the world.
Lua return tables/userdata are allocated before engine entities, so allocation
failure cannot leave a hidden partially returned spawn. Spawned scripts begin
on the next tick; physics synchronization sees their bodies on the current tick.

`AsterRuntime --scene Examples/PrefabPhysics.aster.json` demonstrates a spawner
creating three independently scripted bodies from one sphere prefab. Tests cover
every supported component, identity remapping, absent components, offsets,
global-conflict rejection, oversized prefabs, self-instantiation, Lua return
values and deferred script creation. Example scripts and meshes are Aster-authored;
the shared HDRI retains its existing Poly Haven provenance.

## Editor authoring

`ProjectDocument::InstantiatePrefab(asset, offset)` uses the same rooted loader
and native combined-scene validation on a disposable scene copy, then publishes
through SceneDocument::Apply as one history entry. It returns fresh creation-ordered
UUIDs, not scene handles. Undo removes the whole insertion; redo restores those
same UUIDs. Existing document handles/references expire when the document is
replaced, unlike direct runtime instantiation. Requery by UUID.

The project must be open with no active gesture. Empty prefabs leave scene,
revision and history unchanged. Missing/malformed/root-escaping files, invalid
offsets and combined component-budget failures preserve the previous document.
No source prefab or project files are written. Normal scene Save remains explicit.

In the Assets window, select a `.json` or `.prefab` file and choose **Instantiate
prefab** to place it at its authored positions and select the first new entity.
The action is disabled during play, export or GUI gestures. Validation errors
appear in Diagnostics. The live `prefab.instantiate` command adds optional
translation and uses the same project/document operation; see LiveAgent.md.
This is insertion of independent copies, without prefab links or override tracking.
