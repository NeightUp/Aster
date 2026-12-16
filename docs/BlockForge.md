# BlockForge — Work Order Foundations (Milestone 02)

BlockForge is an industrial engineering puzzle workstation. Career is the primary
mode: transform a supplied chamber into an exact finished blueprint. Clearing rows
is a tool for doing the job. Endless is a separate survival mode using the same
fabrication, geometry, collision, rotation, settling and clearing simulation.
Aster branding, BlockFall and the Lua sandbox are preserved.

## Launch and navigation

Open `Examples/BlockForge.asterproject` in AsterEditor and press Play. Click the
viewport once to capture gameplay input; the activation click is consumed. Escape
or clicking editor UI releases capture. Play uses the authored camera. Enlarge a
small docked viewport or close floating panels for comfortable reading.

From the repository root, standalone development startup is:

```powershell
./build/release/AsterRuntime.exe --scene Examples/BlockForge.aster.json --silent-audio
```

The main menu offers **Career Mode (1)** and **Endless Mode (2)**. Close the native
window to exit: Aster's Lua API has no application-exit command, so no engine
capability was added just for a menu Exit button. Packaged play saves a version 1 player profile with three independent career slots.
Select Career, then press 1, 2 or 3 or click a slot to create or continue it. The slot
number is its stable identifier and label. Each occupied slot shows training status,
credits, reserve and completed orders. Back out with M. Delete requires confirmation.

Editor Play and ordinary loose-scene runs use temporary slots. To test disk storage
from the source scene, add `--save-namespace blockforge-playtest` to the launch
command. This uses a separate development namespace. On Windows the packaged
profile is held under `%LOCALAPPDATA%/Aster/GameData`, in the directory named
`game-` followed by the lowercase UTF-8 hex encoding of `package:BlockForge`.
The file is `record-profile.dat`. See [Scripting.md](Scripting.md) for other platforms.

Career saves when creating a slot, accepting an assignment, settling an assignment,
changing offers or confirming deletion. Each career record holds training and reward
status, credits, reserve, exact scrap, counts, offer page, assignment serial and the
active work order ID if any. The profile has its own version and contains the slots
as individually versioned records. This format reserves profile evolution for later
milestones. There are no timestamps. An unreadable or unsupported profile blocks
Career and keeps the existing bytes. Restore a backup with the game closed. A save
failure pauses further career input and offers a retry of the same transaction.

On reopening a career with an active assignment, the briefing says it restarted.
It restores the original acceptance balance and assignment with its allocation
included once. Chamber edits, processing and interim recovery since acceptance
are discarded. Force quitting can intentionally roll back those changes. Explicit
abandonment still settles actual losses. Use one running copy per storage namespace.

Career starts with three briefings/training jobs. Enter or Start Assignment enters
the workstation. After training, click an offer or use 1�3 or the arrow keys
to inspect it. The first offer is always a zero-reserve reclamation job. More Jobs
(N) pages the handcrafted library. The inspection panel shows both chambers,
affordability, compensation and reference net material. Use Accept Work Order or
Enter to accept the inspected offer. Selection alone leaves the reserve untouched.
Confirmed abandonment settles losses before returning to the menu or
terminal. Cancel confirmation with Q. Terminal Delete Career requires confirmation and clears only the selected slot.

## Workstation controls

| Control | Action |
| --- | --- |
| Left / right mouse click | Place / remove a builder cell, idempotently |
| Palette swatch or 1..9 / 0 | Choose cosmetic color 1..10 |
| Add Piece / Enter | Manufacture a valid piece (Save Changes while editing) |
| Clear Builder / C | Clear the draft |
| Click inventory tile / Tab | Select manufactured piece |
| Edit Selected / E | Copy selected piece into a transactional draft |
| Save Changes / Enter | Validate and commit only the cost difference |
| Cancel Edit / Q | Preserve the original piece/resources |
| Remove Selected / Backspace | Refund that piece's current committed cost once |
| Begin Processing / F | Commit the whole collection (minimum three by default) |
| Left/Right or A/D | Processing horizontal movement with delayed repeat |
| Down / S | Soft drop |
| Up / X; Z | Clockwise; counterclockwise rotation |
| Space | Hard drop (toggle keyboard builder cell during Fabrication) |
| V / Full or Zoom button | Switch the target preview between full height and the marked lower rows |
| B / Overlay button | Toggle target outlines on the chamber in Career |
| H / Hint button | Optional reference-solution hint; freezes gameplay while open |
| P | Pause/resume, retaining the prior phase |
| M / Menu button | Confirm leaving an active run/assignment |
| R | Endless restart; Career confirmed retry/abandonment |

Career training retries restore the original job snapshot. Ordinary Career R does
**not** restore spent reserve: it confirms abandonment, settles losses and returns
to the terminal. Restarting an ordinary assignment means accepting it again with
its new settled reserve. This prevents retry/allocation duplication.

Standard Career equipment uses exactly four connected cells, at most four wide/high,
a 5x5 builder, minimum batches of three and original manufactured orientation.
No precision equipment or queue ordering upgrades are available. Delivery remains
seeded random; inventory order is for selecting/editing, not promised delivery.
Mouse Processing controls and drag painting remain deferred.

## Blueprint and objective inspection

The chamber stays on the left. Career keeps a target preview and counts accessible
at upper right in both phases; inventory tiles remain below during Fabrication.
Processing hides fabrication actions and shows current/next deliveries. Whole
material and credits, controls, recovery and status have separate zones.

The optional overlay marks missing targets with cyan outlines, correct occupied
targets with green outlines, and unwanted occupied cells with red outlines. Starting
waste has a **W** marker in addition to color; it remains waste even after compaction.
Overlay outlines lie behind the active piece and never affect picking/collision.
Cosmetic piece/cell colors do not participate in objective matching.

Inspection counts correct target occupancy, missing targets, unwanted cells and
remaining designated waste. Success requires all four conditions to pass **after
the entire committed batch** finishes and normal clearing/compaction runs. A
mid-batch match is only intermediate progress. Completion is evaluated before
minimum-material failure, so a correct zero-balance product succeeds. Blocked spawn
or inability to fund another minimum batch while incomplete produces a failed job
report. There are no speed objectives or arbitrary job timers.

## Training and verified job library

Coordinates below are zero-based, X from left, Y from bottom. Hints are optional.
Every listed piece is manufactured in the stated original orientation and hard-dropped at the indicated minimum X column after legal horizontal movement.

| Assignment | Starting chamber / target | Reference batches |
| --- | --- | --- |
| Training 01 Basic Fabrication | Empty; target three separated structures | Square at X=0; L cells `(0,0)(1,0)(0,1)(0,2)` at X=3; horizontal four-cell line at X=6 |
| Training 02 Reclamation | Bottom two rows filled at X=2,3,6,7; target empty | Three squares at X=0,4,8, clearing both rows |
| Training 03 Complete Work Order | Same waste as Training 02; target as Training 01 | Reclamation batch, then construction batch; recovery funds the second batch |
| Gap Reclamation | Same geometry as Training 02 | Same three-square reference |
| Deep Slot Reclamation | Bottom four rows filled except X=1,4,8; target empty | Three vertical four-cell rods at X=1,4,8 |
| Separate Assembly | Same construction target as Training 01 | Same construction reference |
| Twin Level Assembly | Empty; three 2x4 pillars at X=0,4,8 | Two three-square batches at X=0,4,8 |

All training uses company-funded virtual stock. Retries do not change career money
or reserves. Training 01/02 success advances training only. Training 03 success
unlocks the terminal and grants a **one-time** starter reserve of 24 and 50 credits
(defaults in Config.lua). Training recovered stock is not banked into the career.

Reference proofs use the **actual Game:Add/Begin/Move/Drop simulation**. Tests cover
six distinct delivery-column permutations for each one-batch training job and all
36 paired permutations for Training 03, induced by legal manufacturing permutations
with the actual seeded shuffle enabled. Every ordinary job is replayed at seeds
1..32 and the shipped seed 1907. These are reference solutions and tested seed/order
assumptions, not claims that every player strategy succeeds or that the references
are mathematically optimal. Definitions support future verified generators; no
procedural generator is implemented.

## Career accounting and compensation

| Ordinary job | Issued | Reference consumption | Recovered | Required reserve | Reference reserve change | Base pay + efficiency bonus |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Gap Reclamation | 12 | 12 | 12 | 0 | +12 | 20 + 5 |
| Deep Slot Reclamation | 12 | 12 | 24 | 0 | +24 | 30 + 5 |
| Separate Assembly | 12 | 12 | 0 | 0 | 0 | 60 + 15 |
| Twin Level Assembly | 12 | 24 | 0 | 12 | -12 | 100 + 20 |

All numbers are provisional and data-driven. The issued allocation is added once
at acceptance to the pre-job career reserve. Between batches, **all** unused whole
material survives, recovery is awarded, and Career grants **no automatic base
allowance**. Piece removal refunds exactly its cost; edits apply only the cost
difference. Returned finished products/settled cells are not liquid material.

Successful settlement banks all remaining liquid material and fractional scrap:

`Ending reserve = Starting reserve + Issued + Whole recovered - Net consumed`.

Whole recovered includes scrap units released during that job. Fractional changes
remain in the hidden buffer. Net consumed is the total manufacturing cost after
refunds/edits, including discarded committed pieces on an interrupted assignment.
There is no automatic refund of pieces/board material at abandonment; remove any
refundable collection pieces before leaving if desired.

Failed/abandoned jobs award no credits and cap returned total material value at
its pre-job value:

`returned micro-units = min(preReserve*scale + preScrap, liquidMaterial*scale + jobScrap)`.

Split this total into whole reserve and fractional scrap. This joint cap prevents
farming company allocations or converting job-earned fractions into free reserve.
Actual losses can reduce reserve; there is no debt or permanent career failure.
The zero-reserve Gap Reclamation offer remains available for recovery. Training
stock is isolated instead of using this ordinary-job settlement policy.

Success pays base compensation plus the configured efficiency bonus if net
consumption is at most the explicit reference expenditure. Unspent wealth and
recovery are not double-counted as efficiency. Reports show inspection, issued,
consumed/reference, recovered, reserve before/after/change, cycles, pieces, lines,
largest clear, base/bonus/total compensation and updated credits. Settlement is
applied once; returning to the terminal cannot pay it again. Credits have no shop
or purchasing function yet.

## Recovery and revised Endless rules

Both modes retain the exact Milestone 01C millionth-unit buffer:

- `scale = 1,000,000`, `rate = floor(Recovery*scale + 0.5)`.
- `units = cleared cells this completed batch * rate`.
- `whole = units // scale`; `combined = oldScrap + units % scale`.
- `bonus = combined // scale`; `newScrap = combined % scale`.

Only whole units are spendable. The remainder stays in `[0,scale)`. Recovery shown
on reports includes whole + bonus; the cycle footer separates a released scrap bonus.
The buffer persists through cycles and successful ordinary jobs, is capped on
failure with the joint-value rule, and resets for a fresh training snapshot/new
Endless restart or confirmed career deletion. Career scrap is saved at checkpoints. At ten columns
and 60%, a row already yields exactly six units; other widths/rates create fractions.

Endless preserves all unused material, removes the old carryover cap, and refills
only what the completed batch consumed, up to the configured standard allowance:

`refill = min(committed batch cost, BaseAllowance)`

`next material = unspent + refill + whole recovery + scrap bonus`.

`BaseAllowance` is the legacy configuration name for this **standard allowance**.
`Carryover` is retained as a legacy developer key but is ignored in both modes.
Startup stock and allowance must fund `MinBatch * MinSize * CellCost`; insufficient
Endless configurations produce a clear validation error. Empty batches cannot
begin and cannot generate refill. With valid equipment/allowance, a completed
Endless batch can always fund another minimum batch; obstruction is the survival
failure condition. Career and Endless never share liquid material accounts.

## Modules, definitions and developer tools

The sandbox-safe generator concatenates fifteen lexical modules into
`Examples/Scripts/BlockForge.lua`: Config, Geometry, Economy, Objectives, WorkOrders, Puzzles,
Simulation, Reference, Career, Saves, Font, Layout, Presentation, Screens and Main. No runtime
loader, filesystem API or new dependency is added. Simulation is shared by both
modes; Reference uses its real actions. Career and work order state are plain data
without scene handles, ready for a future deliberate save/solver interface.

WorkOrders.lua contains IDs, names, descriptions, categories, difficulty, dimensions,
starting material/waste, target cells, allocations, supported constraints, minimum
reserve, recovery, random policy, seed, compensation and reference batches/cost.
Validation rejects malformed/duplicate/out-of-range cells, unsupported materials,
invalid money/configuration, full target rows, invalid reference pieces/batches and
basic cell-conservation violations. Full **starting** rows are legal and clear on
normal settling. Conservation alone is not a solvability certificate; shipped
references are replayed in tests. Reinforced/anchored materials are not supported.

Edit source modules, then run `py tools/GenerateBlockForge.py`. The generator uses the bootstrapped Noto Sans CJK SC 2.004 font, pinned stb and a C++20 compiler. Set `CXX` or `BLOCKFORGE_FONT` to select an equivalent toolchain or font source on another host. The generator replaces
the default scene/project/export recipe, so keep custom authored scenes separately.
The config defaults from Milestone 01 remain: board 10x20, builder 5x5, material 24,
size 4, bounds 4x4, batch 3, capacity 12, cost 1, allowance 12, recovery 0.6, fall 0.8
seconds, seed 1907, randomized delivery and original orientation. New starter reward
keys are CareerStarterMaterial=24 and CareerStarterCredits=50.

Developer tags `BlockForge config KEY=VALUE` and `BlockForge initial X Y` still apply
to Endless. Use `StartInEndless=true` to bypass the menu for a fixture. The generator
supports `--fixture empty|rows|cavity|nearly-full`; `--public` disables scene-tag
configuration/initial loading. Career definitions supply their own settings/seed.
The controller name exposes screen or gameplay state, credits/reserve/training/
completion counts, active piece ID, serial, pending queue IDs, position, material,
statistics and micro-unit scrap for reproducible tests; fractional amounts are not
shown as spendable player currency.

## Builds, export and manual acceptance

Use `./tools/Build.ps1` and `./tools/Build.ps1 -Preset release`; add `-GpuTests` for
explicit Vulkan/editor checks. Integration.BlockForgeGame verifies source/bundle
consistency, reference proofs, economy and the complete real-input career/Endless
navigation loop while preserving the authoring document. Actual results and platform
limits are in [Validation.md](Validation.md).

Use File > Export game in the saved project with BlockForge.asterexport, or:

```powershell
./.tools/cmake-4.5.1-windows-x86_64/bin/cmake.exe --install build/release --config Release --prefix build/blockforge-sdk --component AsterRuntime
py tools/ExportGame.py create --scene-tool build/release/AsterSceneTool.exe --runtime-install build/blockforge-sdk --project Examples/BlockForge.asterproject --recipe Examples/BlockForge.asterexport --output build/BlockForge.zip
py tools/ExportGame.py verify build/BlockForge.zip
```

Extract the ZIP and run its root AsterRuntime.exe without a scene argument.

For manual acceptance: choose Career, read each training briefing, compare the
persistent blueprint and toggle B, inspect W waste markers, complete the three
reference jobs, then choose Gap Reclamation and check the +12 reserve settlement.
Choose Twin Level Assembly with enough reserve, build its two batches, inspect the
pay/efficiency report and -12 reserve change. Return to the terminal, try confirmed
and cancelled abandonment, then return to menu and play Endless independently.
Try both standalone and an enlarged editor viewport. Report configuration, work
order ID, seed, inputs and controller status for bugs. Very small views remain
limited by available pixels. Use 1280x720 or larger for comfortable standalone play and enlarge the editor viewport as needed.

For a persistence playtest, start Career 1 in a packaged run, complete Basic
Fabrication, then close and relaunch. Career 1 should show Training 2. Continue
and add a piece in the reclamation assignment. Close and relaunch again. The
interruption notice should appear, and starting the assignment should restore
all 12 issued material and an empty inventory. Create Career 2 from the slot
picker and confirm Career 1 still shows Training 2. Cancel a Delete prompt and
verify the slot is still playable.

## Workstation presentation

The chamber keeps its position during fabrication and processing. The header shows
phase, material, credits and navigation. The equipment panel shows the fabricator
or the current and next component. The right side contains objective inspection
above the inventory or processing readout. The terminal footer shows controls,
recovery and the latest gameplay message.

Preview frames use four strips outside the grid. Amber marks starting waste, teal
marks target cells, and steel marks ordinary material. The inspection panel labels
cropped rows from the chamber floor. Press V to inspect the full height. Briefing
and job-detail previews use the same full-board scale for start and target.

The generated ASCII glyph meshes use Noto Sans CJK SC with its actual advance
metrics. The game distribution includes the SIL Open Font License under
notices/licenses/NotoSansCJK.txt. The mesh is generated from a 48-pixel em and
retains one pooled entity per visible glyph.

## Experimental Puzzle Pack 01

Use the developer build and choose **Puzzle experiments / 3** from the main menu.
Click a puzzle or press **1–5**. **R** resets the entire puzzle immediately,
**M** returns to puzzle selection, and **H** reveals an optional hint. Hints start
hidden. A completed or failed attempt ends at a separate puzzle result screen.
Puzzle play uses its own material supply and leaves all career saves and balances
alone. Public bundles generated with the public flag hide this route.

| Puzzle | Chamber | Initial material | Default delivery | Experiment |
| --- | --- | --- | --- | --- |
| Interlocking Assembly | 10×20 | 12 | Ordered | Decompose and stack irregular components |
| Irregular Reclamation | 10×20 | 12 | Randomized | Fill irregular gaps and recover 12 material |
| Reclaim and Reshape | 10×20 | 12 | Randomized | Trim a product through a clear |
| Wide Chamber Construction | 14×14 | 24 | Ordered | Plan across two batches |
| Reclamation and Assembly | 10×20 | 12 | Ordered | Recover the supply for a second batch |

The default experiments use exactly four cells per piece, a three-piece minimum
batch and 60% recovery. Ordered delivery follows the order pieces were added.
The reference suites verify all five default solutions and all six delivery
permutations for Irregular Reclamation and Reclaim and Reshape. They establish
legal hard-drop solutions, not timing margins at arbitrary fall speeds or
solvability under arbitrary rule changes.

For comparisons, edit a copy of the developer scene and add named entities using
the existing configuration syntax. For example, use one tag per line:

    BlockForge config RandomDelivery=false
    BlockForge config FallSeconds=2.5
    BlockForge config MinBatch=2
    BlockForge config MinSize=2
    BlockForge config MaxSize=5

The puzzle route uses explicitly supplied Width, Height, Seed, RandomDelivery,
FallSeconds, MinBatch, MinSize and MaxSize overrides. With no explicit dimension
override each puzzle uses its own chamber. A configuration that cannot fit the
blueprint or fund the initial legal minimum is unavailable in the picker.
Overrides are unverified and may change or remove a solution. The standard
developer scene tags still apply to Endless as documented above.
