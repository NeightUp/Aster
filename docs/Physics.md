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
linear-cast CCD. Contact callbacks, queries, collision groups, mesh colliders,
joints, interpolation and angular commands remain pending.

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
