# Capitalism Core Simulator

See [CONTRIBUTING.md](CONTRIBUTING.md) for the fork, branch, build, and pull
request workflow.

This repository contains the game's headless C++ simulation prototype and its
design and experiment documents.

The current executable is a headless C++17 prototype of the revised factory-module simulation. Production facilities have a cell budget (up to 20 cells) and can contain inventory, market-input, manufacturing, internal-transfer, and B2B sale modules. Retail facilities hold inventory, receive goods from company production through internal transfers, and use B2C sales modules to serve consumers.

The current prototype models:

- Logs, beams, cotton, textile, chairs, and tables
- Three factories with timber, textile, and furniture production
- Single- and multi-input production recipes
- Generic, liquid, and freezer storage compatibility with handling-unit capacity
- Delayed market purchases and internal transfers with destination-capacity reservations
- Optional per-handling-unit delivery costs, charged at dispatch and reported separately for market and internal shipments
- B2B wholesale sales points for business buyers and B2C retail sales points for consumers, each connected to one or two inventories and limited by per-tick throughput
- Aggregate per-product demand, continuous inverse-price response, sales, and unfilled market demand
- B2C demand split across rich/middle-class/poor demographic segments (default 20/50/30); rich buyers value quality most, middle-class buyers favor price with some quality sensitivity, and poor buyers are strongly price-focused
- Demographic quality premiums influence each segment's effective offer price; B2B demand remains price-only, and CLI status reports sales by demographic
- Shared regional markets where equal-price outlets rotate sales priority by tick
- Cash, revenue, purchasing/processing expenses, and transfer accounting
- Terminal win/loss outcomes: earn the scenario’s net profit target over starting cash; lose on an unaffordable expense
- Integer weighted-average product costs carried through purchases, transport, production, and sales; inventory reports unit cost and total value, while COGS is informational and not charged twice
- Product quality (0–100) carried through market purchases, inventory blending, production, and internal transfers; output is 80% material quality and 20% labor skill
- Labor skill starts at 50, is uncapped, gains one point every 1,000 completed production batches (never from idle time), and can be trained for $5.00 per point
- Deterministic state hashing
- Versioned simulation save/load through caller-owned C++ streams (format version 6; versions 1–5 remain readable)
- A command-line scenario runner and buildable test target

## Build

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Start the interactive CLI:

```bash
./build/simulation_runner
```

The runner starts the three-factory scenario. Simulation/game commands are
unprefixed, such as `status`, `factories`, `recipes`, `factory 3`, `shipments`,
and `tick 10`. Simulation time advances only when a `tick` command is entered.
Runner-control commands use `/`: `/help` and `/quit`.

Agents can inspect the recipe catalog with `recipes` and change a manufacturing
module's recipe with `recipe <module-id> <recipe-id>`. In the chair-market
prototype, `build <company-id> <chair-recipe-id>` constructs a standard
two-line chair factory supplied by the input market and a separate furniture
store supplied by the factory. The store sells chairs to regional consumers.
Construction costs $250.00 and requires the company to retain at least $100.00
afterward. This builder intentionally supports chair recipes
using beams and textiles; it is not yet a general-purpose factory designer.

DasCapital also uses the core's table line action. It adds an independent
manufacturing module that consumes beams. The line shares the existing
furniture inventory and delivery route. The connected store keeps its chair
offer and gains a separate table offer and regional demand.

Named save slots use `/save <slot>` and `/load <slot>` (for example,
`/save before-expansion`). Slots are stored as versioned `.sav` files in the
runner's `saves` directory. Slot names are case-insensitive and may contain
letters, digits, underscores, and hyphens. The slash prefix is reserved for
runner controls (including future commands such as `/options`); game commands
remain unprefixed.

For agent clients, use JSON Lines responses (one JSON object per command):

```bash
./build/simulation_runner --jsonl
```

Commands are the same in both modes; JSONL mode writes no banner or progress
text to stdout. Each response includes a schema version, success/error result,
current tick, and deterministic state hash. Prices, cash, costs, and other
monetary integers in JSONL responses and saves are in cents. The
`cents_per_dollar` field is 100, and `status` reports the active `profit_target`
in cents. The CLI command `price 16 chairs 1000` sets
the price to $10.00, which is how the human-readable interface displays it.
A single `tick` command is limited
to 1,000,000 ticks.

To start the three-firm recipe competition experiment instead of the default
single-company scenario:

```bash
./build/simulation_runner --scenario recipe-competition
```

Economy, Standard, and Express firms each operate two chair-production lines
and compete for the same regional demand. Equal-price priority rotates so
creation order does not permanently favor a seller. The scenario can also run
in JSONL mode by combining the options.

On Windows, the equivalent commands can be run from Visual Studio's developer terminal or another CMake-capable environment.

The simulation core exposes `Simulation::save(std::ostream&)` and
`Simulation::load(std::istream&)`; the CLI wraps these with named slots and
safe replacement. The current format is version 6; versions 1–5 are still
readable. Serialized state includes inventory valuation, reservations, active
batches, shipments, fractional-demand carry, starting capital, terminal
outcome, accounting totals, and deterministic ID counters.
Unknown future versions and malformed/truncated saves are rejected.

The current scenario represents one single-player region. Its goods market
abstracts outside suppliers and business buyers. B2B demand is for wholesale
sales to businesses; B2C demand is served by retail facilities. Production
facilities can supply their own stores through internal transfers, and external
wholesale sales go through the B2B channel. Both demand curves follow a simple inverse-price
curve: `base demand × (2 × reference price) / (reference price + offer price)`.
This responds continuously to discounts and premiums, approaches twice the base
demand for free goods, and never collapses to zero just because a per-tick
fraction was rounded down. Fractional demand accumulates across ticks at
fixed-point precision.
The prototype does not simulate logging, mining, extraction, player-operated
retail management beyond inventory and pricing, or individual consumers. Regional price/quality differences,
resource-industry expansions, a Consumer Market expansion, multiplayer trade,
and a stock market are future design directions, not implemented systems.

New furniture runs start with $50,000 and target $1,000,000 net profit, so victory
requires at least $1,050,000 in cash. The recipe competition retains its $10,000
net profit target. Saves carry their original target. Saves that predate the
profit target field use the legacy $10,000 target. The company loses immediately when
it attempts a purchase, delivery, or production charge it cannot afford. Once either outcome occurs, simulation
ticks stop; the player can still inspect or save the final state, or load an
earlier save.

Product costing is intentionally a deterministic prototype rule: inventory uses
integer weighted-average costs; market and internal delivery fees are added to
the goods' carrying value; a batch's input value plus processing cost is spread
over its physical output units, with any integer remainder assigned to the
final allocated module/product in stable order. COGS is reported for sold goods but is informational—the cash
expenses already occur at purchase, delivery, and production dispatch, so COGS
is not charged a second time.

The simulation is independent of the presentation engine and the CLI runs
natively on Linux. The current project milestone is the
[Godot migration](GAME_DESIGN_DOCUMENT.md#phase-2--godot-migration-for-the-existing-game)
for both existing scenarios. The CLI remains available for play and
deterministic agent testing. Follow
[demand calibration and bottleneck reporting](NEXT_SIMULATION_MILESTONE.md)
for the simulation roadmap.

## License

The simulation, runner, tests, build scripts, and Blender asset generator are
licensed under the [Mozilla Public License 2.0](LICENSE) (`MPL-2.0`).
This grant covers the software source files marked with that identifier.
