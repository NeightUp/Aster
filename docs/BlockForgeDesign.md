# BlockForge design

## Revised direction and Milestone 02: implemented

BlockForge is an industrial workstation and engineering puzzle simulator. Career
work orders transform a specified starting chamber into an exact finished blueprint;
line clearing is a tool for that transformation. Career is the primary menu mode.
Endless remains an independent survival experience using the same simulation.

Milestone 02 implements three introductory training assignments, four handcrafted
ordinary jobs, a three-offer selection terminal, exact occupancy and waste inspection,
blueprint preview/overlay, session career reserves and credits, fractional scrap,
one-time settlement and reports. Reference replays use real fabrication, delivery,
movement, settling and clearing. Training is tested across all batch permutations;
ordinary jobs have documented tested seeds. The game guide records the actual
economic rules and limits. Milestone 02B adds standalone profile and career checkpoints.
Equipment purchasing and reputation remain future systems.

## Career progression: planned

Reputation should reflect successes, efficiency and failures, influencing complexity
and compensation. Lower reputation should offer simpler and recovery-oriented jobs;
purchased equipment is retained. Every career must have a viable economic recovery
path. Qualifications and promotion to Operations Manager provide a career victory
condition rather than an indefinitely escalating survival requirement.

## Precision equipment: planned

Purchases may unlock one-cell and two-cell fabrication, variable piece sizes, lower
minimum batches and single/double-piece overrides. Precision capabilities may use
cycle-based cooldowns or limited charges, with purchasable cooldown improvements.
These extend the logistics, recovery, rotation-budget and shape restrictions below.
No such restrictions or upgrades are implemented in the current career.

## Post-career Management Mode: planned

Final promotion unlocks engineering puzzles using installed equipment. Individual
operating budgets buy materials and consumable tools instead of accumulating career
compensation. The emphasis shifts toward puzzle solutions and budget efficiency.

## Custom work orders and Fabrication Laboratory: planned

A future editor could author starting/target boards, constraints, equipment and
budgets. Publishing could require the creator to complete the challenge and record
a valid solution as certification. A separate Fabrication Laboratory could support
practice, creative construction, custom blueprints and pixel art.

## Verified generation and Neural Lab: planned

Procedural work orders must use actual simulation rules and attach known legal
solutions. Future agents could research fabrication, placement, multi-cycle planning,
generation, difficulty and economic optimization. Current deterministic reference
tests are useful foundations, not a procedural generator or a stable agent protocol.

## Milestone 01: implemented

A distinct Aster project runs custom connected cell pieces using public Lua APIs.
Fabrication spends/refunds material and commits a finite, seeded delivery queue.
Processing has generic geometry, collisions, normalized clockwise/counterclockwise
rotation with kicks, landing/next previews, row clearing, score and material
recovery. Settled cells persist across cycles. Pause, deterministic restart,
configuration, developer boards and real-game headless tests are included.
[BlockForge.md](BlockForge.md) defines the actual controls, balance, restrictions,
starvation policy and limitations. Future sections below are design goals, **not
implemented systems**. Variable-size geometry is already supported by developer
configuration; progression-driven variable-size manufacturing remains future work.

## Milestone 01B: implemented usability

Mouse fabrication, enabled/disabled buttons, directly selectable collection tiles,
transactional geometry/color editing and ten cosmetic piece colors are implemented.
Color metadata follows cells through normalization, rotation, delivery, settling and
row compaction, with no color-based gameplay rules. Solid joined geometric glyphs
replace the previous separated pixel islands. Reusable Aster viewport/camera rays
support embedded editor and standalone picking with focus, bounds and occlusion gates.

## Milestone 01C: implemented layout and economy polish

The board, fabrication workstation, manufactured inventory, controls and economy/
status footer have separate zones. Processing emphasizes the board/current/next
pieces; pause has a deliberate read-only overlay. Fractional recovery accumulates
in a hidden millionth-unit scrap buffer across completed cycles, releasing a whole
bonus when sufficient scrap is stored. Exact accounting and persistence rules are
in BlockForge.md. Fabrication costs and the default seeded delivery shuffle remain.

## Workstation-terminal presentation: future direction

The separated prototype panels can later become a cohesive workstation/terminal:
a manufacturing surface, inventory rack, processing monitor and compact cycle
receipt. This is a presentation direction, not an implemented terminal, commercial
artwork pass or new gameplay system. Keep operational feedback readable before
adding decorative chrome or animation.

The long-term identity is an original static industrial terminal which evolves as
equipment is installed. The current career terminal is functional prototype UI;
commercial artwork and elaborate animation remain deferred.

## Manufacturing: planned

- Variable-size custom shapes as a progression mechanic.
- Per-cycle allowances for straight, single-bend, double-bend, compact and branched shapes.
- Expanded manufacturing capabilities through upgrades.
- Optional fabrication time limits.
- Possible unlockable individual-cell cosmetic coloring. Ordinary piece colors
  are currently unrestricted cosmetics, with no matching/scoring effects.

## Logistics: planned

Initial delivery is randomized (implemented), with progressive unlocks for queue
previews, priority delivery, partial queue control and eventually full
manufactured-piece queue control. These are intended future logistics upgrades;
the current inventory is for selection/editing, not queue ordering. The
prototype currently grants a single next-piece preview without an unlock.
Future player-defined starting orientations extend the current fabrication
orientation rule. Predetermined external shipment shapes will be revealed during
Fabrication and inserted randomly during Processing. Logistics upgrades may
preserve manufactured-piece relative order. External production demands should
increase with progression and performance.

## Handling: planned

An optional shared rotation budget per Processing phase. Successful 90-degree
rotations consume one unit; failed or geometrically redundant rotations consume
none. Configurable resets, carryover and efficiency rewards, handling upgrades,
and emergency rotation consumables should create preparation/execution tradeoffs.
There is currently no rotation cost or limit.

## Special cores: planned

Cores occupy individual cells within manufactured pieces. The generic cell data
has material, color and core metadata slots; none of these effects are implemented.
Future core indicators require an additional symbol/shape so cosmetic colors alone
do not identify special behavior.

| Category | Core | Intended effect |
| --- | --- | --- |
| Active | Ghost Core | Pass through settled blocks and materialize in a valid cavity |
| Active | Liquid Core | Redistribute piece material into accessible empty spaces while conserving total material |
| Passive | Time Core | Reduce falling speed while its core cell remains on the board |
| Passive | Future cores | Affect recovery, fabrication, logistics or handling |
| Triggered | Amplifier Core | Increase rewards for the line-clear event consuming it |

Cores may be bankable consumable rewards; other rewards may expire after one cycle.
Reinforced, anchored, protected and tool-restricted materials are also future work.
Current designated waste is ordinary removable material with tracked identity.

## Rewards and progression: planned

- Nonlinear multi-line rewards (the prototype has only a simple quadratic score).
- Complete board-clear rewards.
- Permanent upgrades lasting the current run.
- Bankable consumable components and temporary non-bankable benefits.
- Fabrication, logistics, recovery, handling and specialization upgrades.
- Richer production contracts beyond the current handcrafted work orders.
- Adaptive production pressure rather than relying solely on increasing falling speed.

## Design philosophy

Increase the difficulty of decisions before increasing the difficulty of controls.
Preserve meaningful tradeoffs between preparation, execution, resource conservation
and risk. Experimental restrictions should be independently configurable or
disableable wherever practical. Playtest this milestone before expanding scope.

## Long-term objectives: planned

A public itch.io alpha, a potential Steam release and mobile adaptation.
Deterministic headless gameplay simulation is a long-term research target: the
prototype already separates deterministic gameplay data and uses headless tests,
but has no stable external replay/research protocol. Possible Neural Lab
integration for automated gameplay and balancing research remains future work.


## BlockForge Industries and the hidden story (planned)

The fictional industrial fabrication and material reclamation company presents
dry corporate humor, bureaucratic inefficiency and incompetent management.
A first playthrough should primarily feel like an industrial job simulator.
Reclamation might destroy evidence, fabrication might produce fraudulent
replacements, and promotions or administrative authorizations might transfer
apparent responsibility to employees being prepared as scapegoats.

Occasional terminal email could deliver instructions, equipment announcements,
performance feedback and jokes. Replies could range from enthusiastic or neutral
cooperation to reluctance, objections or retaining copies for personal records.
The interface should leave their narrative significance implicit. Fictional output
such as PERSONNEL_TRACKER.EXE, PERSONAL STORAGE: E: and
LOCAL COPY: E:\PERSONAL\MSG_0082.LOG may quietly hint at the story. These strings
represent in-game fiction. They imply no host executables, tracking or drive access.
Retained correspondence could help an observant employee gather evidence and
cooperate with investigators.

Provisional endings include unsuccessful employees accidentally exposing the company
and escaping prosecution, successful employees receiving a promotion while unaware,
exceptional employees becoming scapegoats, and observant informants exposing the
fraud. Thresholds and conditions remain open. Completed workstations could continue
as budget puzzles without recurring story mail. Independent careers and optional
Career+ benefits could coexist with completed saves. The global profile would retain
discovered endings and unlocked benefits. Custom orders, certified community
challenges and creative construction remain planned.

## Workstation expansion after Milestone 02C

The equipment panel can host installed modules and precision charge indicators.
The lower-right inventory can expose logistics and cores as their mechanics arrive.
Equipment purchasing and employee records belong alongside work order inspection in
the career terminal. A future correspondence view and personal archive can sit at
the terminal level. The bounded gameplay footer can later display fictional module
installation messages and incidental clues. These locations are design intentions.
