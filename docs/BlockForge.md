# BlockForge Milestone 01

BlockForge is Aster's manufacturing and falling-block prototype. It is a separate
project; BlockFall and the engine branding are unchanged. Milestone 01 implements
fabrication, a finite processing queue, persistent board state, and material
recovery. No game-specific engine APIs or new dependencies were added.

## Open and play

1. Run `./build/release/AsterEditor.exe` from the repository root.
2. Open `Examples/BlockForge.asterproject` using File > Open Project.
3. Start Play, then click inside the game viewport to capture gameplay input.
   Escape releases editor gameplay focus. The authored camera is used in play.
4. Fabrication starts with 24 material. Use arrows to move the highlighted cursor
   in the 5 by 5 grid. Space toggles a cell. Make four orthogonally connected cells;
   Enter adds the piece. Repeat until at least three pieces are in the collection.
   For example, toggle a 2 by 2 square with Space, Right, Space, Up, Space, Left,
   Space, Enter. C clears the draft. The cursor stays where it was after adding.
5. Tab selects a manufactured piece (marked S); Backspace removes and refunds it.
   F commits the collection and begins Processing. The default shuffles delivery.
6. Left/Right or A/D move, Down/S soft drop, Up/X rotate clockwise, Z rotates
   counterclockwise, Space hard drops. A ghost shows landing and NEXT previews
   the next incoming piece. After the last piece settles, fabrication resumes.
7. P pauses/resumes either phase. R immediately restarts the same seed and
   starting board, including while paused or over. Restart intentionally has no
   confirmation in this prototype. Focus loss freezes updates.

The board remains visible throughout. There is a **keyboard fabrication fallback**,
not mouse picking: public Lua cursor coordinates are window pixels, with no
viewport/camera unprojection or routing API. No sandbox or engine change was made
solely to support mouse picking. Instructions and feedback are rendered in-game.
Use a landscape viewport (16:9 recommended); narrow views may crop side panels.

## Standalone and export

From the repository root:

```powershell
./build/release/AsterRuntime.exe --scene Examples/BlockForge.aster.json --silent-audio
```

This prototype has no audio. Use File > Export game in the saved BlockForge
project, select `BlockForge.asterexport`, validate, then export a ZIP to a new
path. The existing CLI path is also supported:

```powershell
./.tools/cmake-4.5.1-windows-x86_64/bin/cmake.exe --install build/release --config Release --prefix build/blockforge-sdk --component AsterRuntime
py tools/ExportGame.py create --scene-tool build/release/AsterSceneTool.exe --runtime-install build/blockforge-sdk --project Examples/BlockForge.asterproject --recipe Examples/BlockForge.asterexport --output build/BlockForge.zip
py tools/ExportGame.py verify build/BlockForge.zip
```

Extract the archive and run `AsterRuntime.exe` at the archive root without a scene argument.
Packaging includes the generated gameplay bundle, the start scene and its own
original geometric asset/font. It excludes developer source modules and tests.
See [Export.md](Export.md) for platform-specific dependencies and distribution.

## Configuration and developer boards

Edit `Examples/Scripts/BlockForge/Config.lua`, then run
`py tools/GenerateBlockForge.py`. This rebuilds the bundle, assets, default scene,
project and recipe, so save any custom scene under another name first. The Lua
sandbox has no module/file loader: the generator concatenates five lexical source
sections into one script. Runtime never reads source modules or executes a loader.
Geometry and Simulation contain the pure gameplay data/functions; Presentation
and Main adapt scene rendering and input. Tests verify the shipped bundle matches
these sources exactly and exercise those same functions.

All experimental defaults are centralized in Config.lua:

| Key | Default | Meaning |
| --- | --- | --- |
| Width, Height | 10, 20 | Board dimensions; supported 1..20 by 4..30 |
| Grid | 5 | Fabrication side length, 1..8 |
| StartingMaterial | 24 | Initial supply |
| MinSize, MaxSize | 4, 4 | Occupied cell count, 1..64 |
| MaxWidth, MaxHeight | 4, 4 | Bounding limits, at most Grid |
| MinBatch | 3 | Pieces required to process, 1..12 |
| CellCost | 1 | Material cost per occupied cell |
| BaseAllowance | 12 | Supply per subsequent fabrication |
| Recovery | 0.6 | Fraction of cleared cells recovered, 0..1 |
| Carryover | 12 | Independent cap on unused material |
| FallSeconds | 0.8 | Fixed gravity interval, 0.05..60 |
| Seed | 1907 | Integer random seed, 0..2147483647 |
| RandomDelivery | true | Seeded shuffle, false preserves insertion order |
| OriginalOrientation | true | Preserve drawing orientation; false randomizes spawn orientation |
| Developer | true | Enable scene configuration and starting-board tags |

In developer builds, add an empty entity named, for example,
`BlockForge config StartingMaterial=40` or `BlockForge config RandomDelivery=false`
to override one setting without rebundling. Use one entity per key. Invalid
settings fail with a script diagnostic rather than entering a broken game.
Adjust MaxWidth/MaxHeight when reducing Grid. Integer limits, feasible minimum
shape area, and at least one shape that fits the board are checked.

An empty entity named `BlockForge initial X Y` seeds an occupied board cell, where
X/Y are zero-based integers, Y=0 at the bottom. Duplicate/out-of-range cells fail.
Restart restores this board. Generate predefined developer scenes with:

```powershell
py tools/GenerateBlockForge.py --fixture rows
py tools/GenerateBlockForge.py --fixture cavity
py tools/GenerateBlockForge.py --fixture nearly-full
```

Each command replaces the default scene. `rows` leaves a two-cell central gap in
two rows; drop a square to test recovery. `cavity` includes an enclosed cavity;
`nearly-full` stresses spawn failure. Regenerate with no arguments to restore the
empty board. `--public` strips developer scene overrides/initial-board loading
from the bundled runtime and emits an empty scene; regenerate normally to restore
development mode. This is a build choice, not an in-game cheat switch.

The controller name exposes phase, materials, batch count, processed pieces,
lines, score, cycles, recovery, largest clear, active position/rotation, pending
piece IDs and initial seed for headless checks/bug reports. Report configuration,
starting board and ordered inputs alongside that state. IDs are unique within a
run and reset on restart. Each cell carries material/core fields through rotations
and settling; no core effects are implemented.

## Economy and rules

Commit deducts cell count times CellCost; removing a piece refunds exactly that
cost. A maximum of twelve manufactured pieces bounds the prototype UI. Spending
that would prevent finishing the minimum batch is rejected with feedback.
At processing completion, the next supply is BaseAllowance plus
`floor(cleared cells this cycle * Recovery)` plus `min(unspent material, Carryover)`.
The carry cap never reduces the base or recovered award. The visible award line
shows all three amounts. Recovered material aggregates over the whole cycle before
rounding. Rows award `100 * simultaneous lines^2`; hard drops add two points per
cell. Statistics track material manufactured (net of refunds), recovered material,
remaining material, processed pieces, lines, largest clear, cycles and score.

If initial or awarded supply cannot fund MinBatch minimum-size pieces, the run
ends with INSUFFICIENT SUPPLY and R restarts. This is the explicit prototype
starvation rule, not an emergency subsidy. A blocked incoming spawn also ends the
run. Every shape must fit the fabrication grid, configured bounds and board in its
original orientation. Randomized orientation can cause an incoming piece not to
fit a narrow board; it then follows the same spawn-failure rule. Rotations normalize
about the shape's lower-left bounding box with bounded kicks, not competitive SRS.
No fabrication timer, rotation budget, speed escalation, external shipments or
special effects run in Milestone 01.

## Validation and limits

`./tools/Build.ps1` and `./tools/Build.ps1 -Preset release` build and run the suites.
`Integration.BlockForgeGame` exercises real Lua geometry/simulation and the actual
packaged controller through PlaySession, including authoring-document isolation,
asset import and export preflight. Explicit GPU checks `Runtime.BlockForgeGame`
and `Runtime.ExportedBlockForge` require `ASTER_RUN_GPU_TESTS=ON`. Headless checks
cannot establish appearance or mouse usability. Actual observed outcomes are in
[Validation.md](Validation.md). Linux/macOS sanitizer execution requires a supported
host and is not claimed on this Windows workstation.

This is a mechanical prototype: no save/replay format, polished typography,
mouse fabrication, audio, touch controls, campaign or progression UI. Manual
playtesting is the next acceptance step. The next recommended milestone is a
feedback-driven usability and balance pass, with viewport-aware mouse fabrication
as a reusable engine capability if playtesting establishes that need. The future
vision is preserved in [BlockForgeDesign.md](BlockForgeDesign.md).

## File map

Added `Examples/BlockForge.asterproject`, `.aster.json`, `.asterexport`,
`Examples/Assets/BlockForge.gltf`, generated `Examples/Scripts/BlockForge.lua`,
and five source modules in `Examples/Scripts/BlockForge/` (`Config.lua`,
`Geometry.lua`, `Simulation.lua`, `Presentation.lua`, `Main.lua`).
`tools/GenerateBlockForge.py` builds the assets/bundle and developer presets.
`Tests/BlockForgeTests.cpp` and `Tests/BlockForgeSimulation.lua` test the real game;
`Tests/CMakeLists.txt` registers integration/runtime/export checks.
`docs/BlockForge.md` and `docs/BlockForgeDesign.md` describe current and future
behavior. Existing `docs/Architecture.md`, `docs/Validation.md` and
`Examples/Assets/README.md` record delivery, validation and asset provenance.
