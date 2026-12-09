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
