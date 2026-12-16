# Lua gameplay

`Aster` privately links official Lua 5.5.1 sources at commit
`7579fc9d7ed90240487251dfb69168f8e64e9294`; the MIT notice is retained.
Lua compiles as C++ so protected errors unwind C++ objects rather than bypassing
destructors with longjmp. Public engine headers expose no Lua types.

A `Script` component contains one `asset`, a root-confined project-relative text
source path. The editor authors the reference through shared document history;
it does not run gameplay while editing. Runtime loads scripts beneath the scene
directory and rejects sources above 1 MiB. Each entity gets an isolated VM and
module state, even when several entities reference the same source.

Scripts return a table with optional `OnCreate(self, dt)`, `OnUpdate(self, dt)` and
`OnDestroy(self, dt)` functions. `dt` is 1/60 second. Scene changes are allowed
inside lifecycle callbacks, not while evaluating the module. For example:

```lua
local ticks = 0
return {
    OnCreate = function(self)
        self:SetName("Player")
    end,
    OnUpdate = function(self, dt)
        ticks = ticks + 1
        local x, y, z = self:GetPosition()
        self:SetPosition(x + dt, y, z)
    end
}
```

`ScriptWorld::Step` validates references/counts, cleans up removed instances,
then visits a creation-ordered scene snapshot. It loads each new script, calls
OnCreate once, and calls OnUpdate if the entity/script still exists. Earlier
callbacks may destroy later entities; those entries are rechecked and skipped.
Entities created during callbacks enter the next tick's snapshot. A final cleanup
calls OnDestroy once for instances removed during that tick. Removed-script
cleanup and Stop use UUID order. OnDestroy may receive a dead entity; IsAlive
remains safe, while component access rejects stale handles. Changing a script
reference destroys the old instance and creates a new one at the next step.

Runtime calls scripts before physics on each fixed tick, then refreshes rendering
and the authored camera. SetPosition teleports a body on synchronization; use
velocity, impulses or kinematic targets for physical motion. Runtime calls Stop
on normal shutdown. Owners embedding ScriptWorld must call Stop explicitly to
run shutdown callbacks. Its destructor releases VMs without gameplay callbacks.
Scene and optional physics world must outlive ScriptWorld; the physics world
must bind the same scene. All access and source-provider calls are single-threaded.
Source providers must not mutate or reenter the world.

Engine API:

| Function | Result / behavior |
| --- | --- |
| `Aster.CreateEntity(name)` | New opaque entity, at most 100000 scene entities |
| `Aster.FindEntity(uuid)` | Entity or nil |
| `Aster.GetEntities()` | Creation-ordered array of opaque handles |
| `Aster.SpawnPrefab(asset, x,y,z)` | Array of new entities; offset optional |
| `Aster.RayCast(ox,oy,oz,dx,dy,dz)` | Closest physics hit or nil; see `docs/Physics.md` |
| `Aster.OverlapSphere(x,y,z,radius)` | Entity table for solid/sensor sphere overlaps in creation order; see `docs/Physics.md` |
| `entity:OverlapBody()` | Current collider overlaps, self excluded; includes sensors/sleeping bodies; see `docs/Physics.md` |
| `entity:IsAlive()` | Safe after destruction |
| `entity:Destroy()` | Destroys the live entity |
| `entity:GetUUID()` | Persistent UUID string |
| `entity:GetName()`, `SetName(name)` | Tag access; setter adds Tag if absent |
| `entity:GetPosition()`, `SetPosition(x,y,z)` | World position |
| `entity:GetScale()`, `SetScale(x,y,z)` | Signed scale |
| `entity:GetRotation()`, `SetRotation(w,x,y,z)` | Quaternion |
| `entity:GetLinearVelocity()`, `SetLinearVelocity(x,y,z)` | Synchronized physics velocity |
| `entity:AddImpulse(x,y,z)` | Dynamic body impulse |
| `entity:GetAngularVelocity()`, `SetAngularVelocity(x,y,z)` | World-space radians/second; vector length at most 1000 |
| `entity:AddAngularImpulse(x,y,z)` | Dynamic world-space angular impulse; see `docs/Physics.md` |
| `entity:MoveKinematic(x,y,z,w,qx,qy,qz)` | Target for the next physics tick |
| `entity:PlayAudio()`, `StopAudio()` | Restart or release the entity's audio voice |
| `entity:PauseAudio()`, `ResumeAudio()` | Pause/resume the existing cursor |
| `entity:IsAudioPlaying()` | Current source playback state |

Render components also have typed accessors. Each getter returns nil when the
component is absent; otherwise it returns the values listed below. Setters add
or replace the component and return no values. Each matching `RemoveCamera`,
`RemoveMeshRenderer`, `RemoveEnvironment`, `RemoveDirectionalLight` or
`RemoveRenderSettings` returns whether it removed a component.

| Getter / setter | Values in argument/return order |
| --- | --- |
| `GetCamera()`, `SetCamera(fov, near, far)` | Vertical FOV in radians, near clip, far clip |
| `GetMeshRenderer()`, `SetMeshRenderer(asset, mesh)` | Project-relative asset, unsigned 32-bit mesh index |
| `GetEnvironment()`, `SetEnvironment(asset, intensity, rotation)` | HDR asset, intensity, Y rotation in radians |
| `GetDirectionalLight()`, `SetDirectionalLight(r,g,b,intensity)` | Linear RGB in [0,1], radiance multiplier |
| `GetRenderSettings()`, `SetRenderSettings(ev, shadows, ao, radius, bias, strength)` | Exposure stops, two booleans, ambient radius/bias/strength |

Writes use the existing component validation rules, including the scene's single
environment/settings and four directional light limits. Rejected setters leave
the component and existing entity handles unchanged. Asset setters validate
portable references; asset loading and mesh-index availability are checked by
the rendering/asset system, so package any resources a script may select. These
methods work without a GPU. Reads copy values and never expose component storage
to Lua. Mutations are restricted to lifecycle callbacks. Removing a component is
immediate; later rendering uses the new scene data.

`GetScript()` returns the asset string or nil; `SetScript(asset)` adds/replaces
the reference and `RemoveScript()` returns whether it removed one. Reassigning
the same asset keeps its VM. Changing/removing a running script finishes the
current callback, then the world's cleanup calls its OnDestroy once and releases
that VM. A replacement for the current instance starts on the next Step. Adding
a script to an existing entity later in the current creation-ordered snapshot
can start it in that same Step; newly created entities wait for the next snapshot.
OnDestroy may edit references, but shutdown does not start new instances.

`GetAudioSource()` returns asset, volume, loop, spatial and autoPlay, or nil.
`SetAudioSource(asset, volume, loop, spatial, autoPlay)` adds/replaces those values;
the last three arguments must be booleans. `RemoveAudioSource()` returns whether
it removed one. These operations validate the 256-source limit, paths, volume
and transform bounds without opening a device or decoding clips. The next audio
synchronization loads changed assets, applies volume and releases removed voices.
Structural changes retain AudioWorld's existing restart/autoplay behavior;
use StopAudio before removal when immediate voice release is needed.
Script setters similarly preflight the 256-reference limit without loading code.
Rejected writes restore prior values or remove a tentative addition. Assets
selected dynamically must be included in the export recipe.

Transform getters return identity defaults when absent; setters add Transform.
Physics shape/scale constraints also apply to transform writes. All numbers must
fit finite floats; body commands retain the bounds in `docs/Physics.md`. Names
are limited to 4096 bytes. Entity userdata cannot be manufactured by Lua, and
does not hold a raw scene pointer. Script state is transient and is not serialized.

VM allocations are limited to 8 MiB per instance and 64 MiB per world; at most
256 instances are accepted. Module execution and each callback have a one-million
Lua instruction budget. Base/math/table/string/UTF-8 libraries are available.
Filesystem, process, native module, debug and coroutine libraries are absent;
load/loadfile/dofile, collectgarbage, print/warn and Lua pcall/xpcall are removed.
This keeps instruction-budget errors from being swallowed by script protected
calls. Native library operations are memory-bounded but are not a hard wall-clock
timeout. These are application resource controls, not an OS security boundary.

Runtime errors include entity UUID, source and callback context and fault the
world. Earlier scene changes from the callback remain; gameplay ticks are not
document transactions. Recreate the world after repair. Stop attempts all remaining
OnDestroy callbacks, releases all instances, then reports the first failure.
Stop is idempotent. A failed OnCreate still receives one Stop cleanup attempt.

Run `AsterRuntime --scene Examples/ScriptedPhysics.aster.json` for independently
scripted bouncing spheres. Validated prefab spawning is documented in `docs/Prefabs.md`.
Keyboard/mouse queries, viewport/camera cursor and press rays, logical image size,
and fixed-tick edge handling are documented in `docs/Input.md`.
Closest-hit `Aster.RayCast` queries and return values are documented in `docs/Physics.md`.
Body/collider definition editing is documented in `docs/Physics.md`.
Editor play controls run a separate
scene clone; see `docs/PlayMode.md`.
Audio sources and lifecycle controls are
documented in `docs/Audio.md`.


## Game data storage

`Aster.ReadSave(key)` returns a binary Lua string, or nil and a reason.
`Aster.WriteSave(key, bytes)` returns true, or nil and a reason. The APIs work
inside lifecycle callbacks. Reasons are `missing` (reads), `disabled` (no host
store), and `storage error` (invalid input, I/O or unsafe entry). Keys contain
1–32 lowercase ASCII letters, digits or hyphens. A record is at most 16 KiB of
opaque bytes, with up to 32 records per namespace. Games own their data-only serialization, validation and versioning.
There is no Lua filesystem or code evaluation involved in loading a record.

The standalone runtime supplies the exact package name as the game identity,
prefixed by `package:`. Publishers should use a distinct, stable package name.
`--save-namespace NAME` explicitly enables storage for a loose scene in a
separate `development:` namespace. Editor, smoke and benchmark runs cannot
access standalone data. Embedded hosts can provide an explicit GameStorage
capability whose lifetime encloses ScriptWorld.

Roots are LocalAppData/Aster/GameData (Windows), Library/Application Support/
Aster/GameData beneath the home directory (macOS), and XDG_DATA_HOME/Aster/
GameData or ~/.local/share/Aster/GameData (Linux). Namespace directories use
hex-encoded identity bytes, segmented into path components for long identities. Records reject path syntax, symlinks and Windows
reparse points. The store assumes the user's OS data directory is under their
control. It is not a security boundary against another local process running
as that user and racing filesystem changes. Writes stage a new file on the same
volume and atomically replace the old record after a successful close. This
reduces interrupted-write risk and does not guarantee power-loss durability.
There is no cross-process transaction locking or backup rotation.
