# BlockFall integration game

BlockFall is a playable falling-block example authored with the public scene,
Lua, input, mesh and audio APIs. It exercises game creation and distribution
without adding a game-specific engine component or runtime dependency.

Open `Examples/BlockFall.asterproject` in the editor and start Play.
Choose View… > Scene camera preview in the viewport to preview the authored game composition,
then click inside the viewport to route gameplay input.

For the standalone runtime:

```powershell
./build/release/AsterRuntime.exe --scene Examples/BlockFall.aster.json --silent-audio
```

The silent flag keeps audio offline. Omit it for device output. The authored
project/export recipe includes the Aster-owned geometry, geometric lettering,
gameplay script and quiet lock tone. Generate the scene and geometry again with
`py tools/GenerateBlockFall.py`; this does not overwrite the Lua gameplay source.
Use the normal editor/CLI export flow with `BlockFall.asterexport`.

| Control | Action |
| --- | --- |
| Left/Right or A/D | Move, with delayed repeat |
| Down or S | Soft drop |
| Up or X; Z | Clockwise; counterclockwise rotation |
| Space | Hard drop and lock |
| P | Pause/resume |
| R | Restart the same seeded game |

The board has ten columns and twenty rows, seven-piece bags, a landing ghost,
next-piece preview, numeric score/line counters and pause/game-over panels.
Focus loss freezes gameplay. The controller's starting name accepts
`BlockFall seed=N`, where N is an integer in [1,2147483647]; default 1907 gives
repeatable demonstrations. Restart repeats that seed. Movement uses a discrete
gameplay grid.
Other integration scenes exercise Jolt and the complete gameplay API.

Single/double/triple/four-row clears award 100/300/500/800 times the current
level, starting at one and increasing every ten lines. Soft/hard drops add
one/two points per cell. The display caps score at 999999 and lines at 999.
The example uses immediate locking and simple horizontal/vertical rotation
kicks; it does not implement competitive timing/SRS, hold, replays or save games.

Authored starting cells can be named `BlockFall cell X Y`, with zero-based
column/row and an existing BlockFall palette mesh (indices 0-6). Duplicate,
out-of-range or already-full starting rows are rejected by the script. Starting
cells are recreated on restart, and changes remain inside the play clone.

Headless behavioral checks drive the real Lua script through PlaySession. They
cover movement/walls/rotation, soft/hard drop, bag distribution, pause/focus,
game-over/restart, all four row-clear counts and corresponding visible numeric
meshes, real imports/export preflight, and unchanged authoring documents.
Explicit GPU/runtime/export checks are registered separately. Actual platform
results are recorded in Validation.md; test registration alone proves no result.
