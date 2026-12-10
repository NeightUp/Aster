# Rigid body simulation

The headless `Aster` library integrates CPU-only Jolt 5.7.0 at immutable commit
`cf16769bb0ede9c45d57d06068ff0689e9702f5c`, with its MIT notice retained.
Jolt types remain private to `PhysicsWorld`. The build uses double-precision
positions, a portable CPU baseline, and deterministic upstream math settings;
this does not promise bit-identical games across platforms or engine versions.

Each physics entity requires `Transform`, `RigidBody` and `Collider` together.
The inspector's Set physics and Remove physics operations apply the pair as one
validated undoable transaction. Agent JSON Patch commands use the same validation.
The editor authors bodies; it does not yet provide a simulation play mode.

`RigidBody` has `motion` (`static`, `kinematic`, `dynamic`), `mass` in kilograms
([0.001,1000000]), `friction` and `restitution` ([0,1]), `gravityScale` ([-10,10]),
boolean `sensor` and `continuous`, and `linearVelocity` (three initial world-space
components, each within +/-10000). Static initial velocity must be zero.
`Collider` is one of:

- `{"shape":"box","halfExtents":[0.5,0.5,0.5]}`
- `{"shape":"sphere","radius":0.5}`
- `{"shape":"capsule","radius":0.5,"halfHeight":0.5}`

Capsules extend along local Y; halfHeight measures the cylinder, excluding caps.
Dimensions must be finite in [0.001,10000], both before and after scaling.
Boxes support nonuniform absolute scale. Spheres/capsules require uniform absolute
scale. Negative scale mirrors visuals while preserving these symmetric colliders.
Physics positions stay within +/-1000000 per axis; zero scale is rejected.

`PhysicsWorld` binds a scene that must outlive it. Access is single-threaded.
`Step` synchronizes scene edits, advances 1/60 second with gravity (0,-9.81,0),
then publishes dynamic/kinematic poses while preserving scale. Static bodies stay
fixed. Call `Synchronize` before body commands after structural or definition
edits. Pose edits teleport bodies. Shape/body edits rebuild them, preserving velocity
when the entity and authored initial velocity are unchanged. Destroyed, foreign,
and recreated handles are rejected. Runtime velocity is transient; saving writes
the current scene pose and authored initial velocity, not a solver checkpoint.

Commands expose linear velocity, dynamic impulses and one-tick kinematic targets.
Kinematic target velocity stops after its tick; explicit kinematic linear velocity
continues. Sensors permit overlap without response. Continuous dynamic bodies use
linear-cast CCD. Contact callbacks, other shape queries, collision groups, mesh colliders,
joints and interpolation remain pending.

World-space angular controls complement linear velocity and impulses:
`GetAngularVelocity(entity)` returns radians/second; `SetAngularVelocity(entity,
velocity)` accepts finite vectors of length at most 1000 radians/second for
dynamic/kinematic bodies. `AddAngularImpulse(entity, impulse)` accepts finite
world-space angular momentum changes (kg*m^2/s), with each component within
+/-1000000, for dynamic bodies only. Jolt applies the rotated inertia tensor and
caps the resulting angular speed at 1000. Static getters return zero; static
writes and kinematic impulses are rejected. Like linear commands, native callers
must synchronize body changes first. Lua methods synchronize before use and
require a physics service and lifecycle callback.

Explicit angular velocity cancels the one-tick kinematic target's automatic stop,
preserving the current linear velocity. Explicit linear velocity has the matching
behavior for angular velocity. MoveKinematic still stops both velocities after
its tick when neither explicit velocity command overrides it. Live velocities
are simulation state, not additional serialized authored components.

`RayCast(origin, displacement)` synchronizes scene edits and returns the closest
`PhysicsRayHit` (entity handle, segment fraction, position and outward normal), or
nullopt. The displacement specifies both direction and length; it is not normalized.
Its length must be in [1e-6,1000000], and both endpoints must stay within
+/-1000000 per axis. All values must be finite. Static, kinematic, dynamic and
sensor colliders participate. Equal-distance hit ordering is unspecified. Starting
inside a solid collider returns fraction zero and a normal opposite the ray;
this convention avoids an undefined surface normal for an interior point.
There are no per-query exclusion/layer filters yet. Queries do not advance time
or publish simulation poses. Returned handles have the normal scene lifetime.

Lua callbacks can call `Aster.RayCast(ox,oy,oz,dx,dy,dz)`. A miss returns nil; a hit
returns entity,fraction,px,py,pz,nx,ny,nz. A physics world is required. Like other
physics APIs, this is unavailable during module initialization.

`OverlapSphere(center, radius)` returns an owned vector of entity handles for
static, kinematic, dynamic and sensor bodies touching a sphere. Results contain
each body once, in entity creation order, with at most the world's 4096 bodies.
It uses narrow-phase collider geometry with Jolt's contact tolerance, rather than
returning broad-phase bounding-box candidates. Radius must be finite and in
[0.001,10000] metres; the complete query bounds must stay within +/-1000000 per
axis. Queries synchronize valid scene edits without advancing simulation or
changing scene poses. Handles retain their usual scene lifetime. There are no
per-query exclusions, layer filters or contact details in this result.

Lua `Aster.OverlapSphere(x,y,z,radius)` returns a 1-based entity table, empty on a
miss. A physics service and an active lifecycle callback are required, as for
RayCast. Invalid arguments or invalid body definitions raise contextual script
errors. Query results are snapshots and do not keep entities alive.

`OverlapBody(entity)` uses the entity's current box, sphere or capsule collider
as the narrow-phase query shape and excludes the source body. It returns unique
other entities in creation order (at most 4095), including sensors, sleeping
bodies and static/static geometry. Scene edits synchronize first; no simulation
time advances. Signed/nonuniform box scale and rotation are included. The query
retains the source shape and releases its body lock before searching other bodies.
Lua calls `entity:OverlapBody()` during a lifecycle callback with a physics service.

These are current geometric snapshots with Jolt's contact tolerance, not solver
contact events, impulses or collision-layer decisions. In particular, Jolt
removes solver contact records when a body sleeps; this geometric API still finds
resting overlaps. Destroyed handles in an earlier returned table remain stale,
and a fresh query observes removal/replacement. Contact callbacks remain pending.

Lua can author body definitions without a PhysicsWorld service:

| Method | Behavior |
| --- | --- |
| `SetBoxBody(hx,hy,hz)` | Set local half extents; add a default dynamic body if absent |
| `SetSphereBody(radius)` | Set local sphere radius with the same body behavior |
| `SetCapsuleBody(radius,halfHeight)` | Set local Y capsule dimensions with the same body behavior |
| `GetCollider()` | Shape string plus box half extents, sphere radius, or capsule radius/half-height; nil if absent |
| `GetRigidBody()` | motion,mass,friction,restitution,gravityScale,sensor,continuous,vx,vy,vz; nil if absent |
| `SetRigidBody(motion,mass,friction,restitution,gravityScale,sensor,continuous,vx,vy,vz)` | Replace body properties using an existing collider |
| `RemovePhysicsBody()` | Remove body and collider together, return whether either existed |

Motion is exactly static, kinematic or dynamic. Sensor and continuous arguments
must be booleans. Velocity arguments describe authored initial velocity, not the
solver's current velocity; use SetLinearVelocity for a live velocity change.
Shape setters preserve existing body properties. An absent Transform is added
with identity values; existing transforms are preserved, including signed scale.
Removal keeps Transform. All mutations require a lifecycle callback and retain
the component/dimension/scale/count bounds described above.

The shared headless `SetPhysicsBody(scene, entity, body, collider)` operation
commits body/collider/required Transform together. It preflights the entire scene
and restores previous values/removes tentative additions on failure, preserving
existing entity identities and component references. `RemovePhysicsBody` removes
both components. These operations edit scene data only; physics observes edits
on its next synchronization (including ray/velocity commands), without an extra
simulation tick. Backend rebuild/fault semantics remain as described below.

The world allows 4096 bodies, 65536 candidate pairs and 16384 contact constraints.
It starts with a 16 MiB temporary arena and permits upstream heap fallback.
Validation and shape preparation precede synchronization mutations. Invalid input
can be repaired and retried. Allocation/backend failures during mutation or an
update capacity error fault the world; create a new world after repairing the
scene. Scene output is published only after all computed poses validate.

`FixedStepClock` caps catch-up at eight ticks and accepts at most 0.25 seconds
per rendered frame, reporting dropped time. Failed callbacks retain pending time.
`AsterRuntime --scene Examples/Physics.aster.json` runs a falling-spheres example
using the shared material gallery assets. Runtime refreshes the authored camera
after simulation, so camera bodies follow their resulting pose.

Behavioral tests exercise contact settling, mass/impulses, thin-floor CCD, sensors,
capsules, kinematics, minimum-radius spheres, scene ownership, failed input recovery,
serialization and bounded clocks. GPU runtime and live editor agent tests cover
presentation, resize, authoring, history and saving. Platform results are recorded
in the architecture document after validation; configuration alone is not evidence.
