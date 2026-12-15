# BlockForge Milestones 01, 01B and 01C

BlockForge is Aster's manufacturing and falling-block prototype. It is a separate
project; BlockFall and the engine branding are unchanged. Milestone 01 implements
fabrication, a finite processing queue, persistent board state, and material
recovery. Milestone 01B adds mouse fabrication, transactional editing, cosmetic
colors, solid lettering and a new layout. Milestone 01C separates functional
zones and adds hidden fractional scrap recovery. Reusable viewport picking was added
to Aster; no game-specific engine API or new dependency was added.

## Open and play

1. Run `./build/release/AsterEditor.exe` from the repository root.
2. Open `Examples/BlockForge.asterproject` using File > Open Project.
3. Start Play, then click inside the game viewport to capture gameplay input.
   Escape releases editor gameplay focus. The authored camera is used in play.
4. Left-click builder cells to place blocks; right-click occupied cells to remove
   them. Hover highlights the cell without moving the keyboard cursor. Click a
   palette swatch to choose one of ten cosmetic colors (the default is neutral).
5. Click **Add Piece** to manufacture the valid connected shape. **Clear Builder**
   clears the draft. At least three pieces are needed before **Begin Processing**
   enables. Disabled buttons cannot change resources or pieces; feedback explains
   invalid geometry, insufficient resources and minimum batch requirements.
6. Click a collection tile to select it (gold outline, stable ID). **Edit Selected**
   copies it into the builder; **Save Changes** replaces it only after validation.
   **Cancel Edit** leaves its original geometry/color/resources intact. Saving
   deducts/refunds only the cost difference and preserves ID and collection order.
   **Remove Selected** refunds its committed cost once. Finish/cancel an edit
   before removing pieces or beginning Processing.
7. During Processing: Left/Right or A/D move, Down/S soft drop, Up/X rotate
   clockwise, Z counterclockwise, Space hard drops. The board, current-piece,
   next-piece and landing-outline previews retain cosmetic color. Fabrication
   controls are hidden. Mouse clicks do not drop or rotate pieces.
8. P pauses/resumes either phase. R immediately restarts the same seed and starting
   board, including while paused or over. Focus loss freezes gameplay. No restart
   confirmation is used in this prototype.

Keyboard fabrication remains available: arrows move the cursor, Space toggles a
cell, Enter adds/saves, C clears, Tab selects the next collection tile, E edits,
Q cancels, Backspace removes, F begins Processing, and 1..9/0 select colors 1..10.
For a quick square: Space, Right, Space, Up, Space, Left, Space, Enter. The cursor
stays where it was. Mouse input does not require keyboard navigation.

Editor Play automatically uses the authored camera; Stop restores the authoring
camera choice. The activation click captures input and is deliberately consumed.
Click again to place a cell. Escape or clicking editor UI releases capture.
Right-click never orbits the editor camera during Play. Floating editor windows
can obscure the viewport; move/close them or enlarge the viewport for playtesting.
Ordinary landscape runtime windows fit the full interface, and the game camera
adapts its field of view as the viewport changes. Very small docked views remain
limited by physical pixel count; enlarge them for comfortable text and previews.

Dragging/painting and optional mouse Processing controls are intentionally deferred;
only discrete click edges mutate the builder or activate buttons.

## Screen organization and phases

The left board retains the full-height primary play area, with a secondary score
and lines readout beneath it. During Fabrication the central panel is the
workstation: material, cost, grid, validity, palette and production actions. The
right inventory has its own header, batch count, selection/edit actions, twelve
spaced tiles and stable IDs. A delivery label states **DELIVERY RANDOMIZED** with
the default configuration; inventory position is not promised delivery order.

During Processing, the workstation and inventory are replaced by spacious current
and next-piece panels, prominent score/lines and a remaining-delivery count.
Fabrication actions are hidden. A single contextual controls line sits above the
footer; economy and status each get their own footer line. They no longer share
positions with processing instructions. Pause retains the phase's read-only layout,
disables fabrication actions, and overlays a bordered PAUSED / P TO RESUME panel on
the board. Game Over uses the same intentional overlay with restart guidance.

Delivery still uses the run's deterministic seeded shuffle by default. The developer
RandomDelivery=false option remains a testing aid; partial/full queue control is a
future logistics upgrade, not a current player ability.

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
sandbox has no module/file loader: the generator concatenates six lexical source
sections into one script. Runtime never reads source modules or executes a loader.
Geometry and Simulation contain the pure gameplay data/functions; Layout shares
button/grid/tile rectangles between drawing and hit tests. Presentation and Main adapt scene rendering and input. Tests verify the shipped bundle matches
these sources exactly and exercise those same functions.

All experimental defaults are centralized in Config.lua:

| Key | Default | Meaning |
| --- | --- | --- |
| Width, Height | 10, 20 | Board dimensions; supported 1..20 by 4..30 |
| Grid | 5 | Fabrication side length, 1..8 |
| StartingMaterial | 24 | Initial supply |
| MinSize, MaxSize | 4, 4 | Occupied cell count, 1..64 |
| MaxWidth, MaxHeight | 4, 4 | Bounding limits, at most Grid |
| MinBatch | 3 | Pieces required to process, 1..Capacity |
| Capacity | 12 | Maximum collection size, 1..12; all slots fit without scrolling |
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
run and reset on restart. Each cell carries material/core/color fields through rotations
and settling; no core effects are implemented.

## Economy and rules

Commit deducts cell count times CellCost; removing a piece refunds exactly that
cost. Capacity (at most twelve) bounds the prototype collection. Spending
that would prevent finishing the minimum batch is rejected with feedback.
At successful processing completion, the next supply is:

`BaseAllowance + whole recovery + scrap bonus + min(unspent material, Carryover)`.

Recovery uses exact integer accounting at six decimal places:

- `scale = 1,000,000`
- `rate = floor(Recovery * scale + 0.5)` (nearest millionth, ties upward)
- `units = cleared cells this cycle * rate`
- `whole recovery = units // scale`
- `combined scrap = previous scrap + units % scale`
- `scrap bonus = combined scrap // scale`
- `new hidden scrap = combined scrap % scale`

Only full material units are spendable or displayed. The buffer stays in
`[0, scale)` and can release at most one extra unit per cycle. It survives
Fabrication, edits, pause, zero-clear cycles and Game Over until restart; it is
independent of the unused-material carry cap and cannot be spent or refunded.
An unfinished Processing phase awards nothing yet. Restart resets the buffer,
bonus history, awards and all other gameplay state. Run state is transient;
there is no persistence across closing/reloading the game.

The footer shows the last completed cycle's base, whole recovery and carryover.
A highlighted **SCRAP BONUS 1** badge means one additional spendable unit was
released; do not add it twice to the recovery number. **SCRAP SAVED** acknowledges
retained partial progress without showing fractional amounts. Total recovered
statistics include whole recovery plus bonuses. The starting footer instead
identifies the starting supply.

Example: two cleared cells at 60% produce 1 whole unit and 0.2 hidden units.
Five such completed cycles award 6 total recovered units: five ordinary units
and one bonus. Carryover may be zero without losing that hidden progress.
At the default ten-cell board width and 60% efficiency, each full row already
recovers exactly 6 units; there is no fractional scrap from those defaults.
Whole-unit leftovers below a piece's cost still use the ordinary carryover rule;
material is not rounded to multiples of four, and fabrication costs are unchanged.
Use a different width or efficiency to exercise partial recovery (for example,
a ten-cell row at 65% yields 6 whole units plus 0.5 hidden units).

The carry cap never reduces the base, whole recovery or scrap bonus. Rows award `100 * simultaneous lines^2`; hard drops add two points per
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

This is a mechanical prototype: no save/replay format, runtime font shaping,
audio, touch controls, campaign or progression UI. The next step is user playtesting
of the mouse/editor interface and balance, before adding gameplay systems. The
future vision is preserved in [BlockForgeDesign.md](BlockForgeDesign.md).

## Text and colors

Milestone 01 rendered every on-pixel as a separate inset rectangle: visible gutters
fragmented the glyphs, especially below one screen pixel. The font still uses the
Aster-owned 3 by 5 uppercase masks, but adjacent on-pixels now form solid horizontal
strokes with no gutters and a tiny overlap at shared row edges. UI labels, controls
and previews have separate positions and depth layers. We inspected the old and new
Vulkan output, including standalone and embedded editor views. No font library or
new licensed artwork is needed. This is an interim solid geometric font, without
anti-aliasing, Unicode shaping or resolution-independent font hinting. Very small
views still show ordinary raster aliasing, but no intentional striped strokes.

The ten unlit palette entries are cosmetic: no score, geometry or economy rule
reads color. Each piece stores its selected color and every occupied cell stores
color metadata; normalization, rotation, settling and row compaction preserve it.
Cell gutters separate neighbors; landing previews are hollow translucent outlines,
while selection uses a gold border and IDs. Future special cores must additionally
use a symbol/shape, not ordinary color alone.

## File map

Added `Examples/BlockForge.asterproject`, `.aster.json`, `.asterexport`,
`Examples/Assets/BlockForge.gltf`, generated `Examples/Scripts/BlockForge.lua`,
and six source modules in `Examples/Scripts/BlockForge/` (`Config.lua`,
`Geometry.lua`, `Simulation.lua`, `Layout.lua`, `Presentation.lua`, `Main.lua`).
`tools/GenerateBlockForge.py` builds the assets/bundle and developer presets.
`Tests/BlockForgeTests.cpp` and `Tests/BlockForgeSimulation.lua` test the real game;
`Tests/CMakeLists.txt` registers integration/runtime/export checks.
`docs/BlockForge.md` and `docs/BlockForgeDesign.md` describe current and future
behavior. Existing `docs/Architecture.md`, `docs/Validation.md` and
`Examples/Assets/README.md` record delivery, validation and asset provenance.

## Manual Milestone 01B acceptance checklist

1. Open the project and Play; click blank viewport space once to capture. Make a
   square with four left-clicks, pick a palette color and click Add Piece. Confirm
   material drops by four, the preview keeps its color, and the tile has an ID.
2. Right-click a builder cell twice: it is removed once. Left-click a filled cell
   twice: it remains a single cell. Try disconnected cells and incomplete shapes;
   Add stays disabled and the feedback describes the problem.
3. Manufacture three differently colored pieces. Click each tile to select it;
   Edit Selected loads that exact piece. Remove a cell to make an invalid edit,
   try Save, then Cancel. Confirm original preview, ID and materials remain intact.
4. Edit again, recolor and Save: ID and tile position stay unchanged and cosmetic
   changes cost nothing. With developer variable-size limits, add/remove connected
   cells and verify only the cost difference is deducted/refunded. Remove a saved
   piece and verify exactly its current cost is refunded.
5. Begin Processing after reaching the minimum. Confirm keyboard movement/rotation,
   next preview, hollow landing outline, colors on settled cells, pause/restart and
   return to Fabrication. Clicking former button locations must not drop a piece.
6. Resize an ordinary landscape game window and an editor viewport. Confirm controls
   remain visible and clicks follow the resized grid. Click editor panels (including
   an overlapping floating panel) to release capture; they must not paint the grid.
   Confirm right-click removes cells without orbiting. Escape releases capture.
7. For the full twelve-tile test set StartingMaterial=48 (or more), manufacture twelve
   four-cell pieces and inspect/select/edit the final tile. All rows fit without
   scrolling. Restore the default configuration when finished.

Automated logical-DPI/offset/resize mappings are tested. Please additionally try
physical display scaling and moving the editor between monitors: a physical
multi-DPI monitor matrix has not been manually validated here.


## Manual Milestone 01C acceptance

Open the updated project, start a new Play session, and inspect Fabrication at an
ordinary landscape window size. Confirm the board, workstation, inventory and
footer are visibly separate; all twelve manufactured tiles still fit. Manufacture,
select, edit/recolor and refund pieces as before. Begin Processing and confirm the
workstation controls disappear, current/next deliveries and score stand out, and
controls/economy/status do not overlap. Pause/resume both phases and check the board
overlay and disabled actions. Restart must clear recovery history and show starting
supply again. With fractional recovery settings, watch for SCRAP SAVED and an
occasional highlighted bonus; no fractional currency should be shown.
