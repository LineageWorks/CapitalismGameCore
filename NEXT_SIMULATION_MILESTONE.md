# Next Simulation Milestone: Demand Calibration and Bottleneck Reporting

**Status:** Proposed next milestone; no balance changes are authorized by this
plan alone.

**Project context:** Continue this milestone in the existing headless Linux
build. Godot is selected for later presentation work, but this milestone does
not require engine integration. Keep implementation and review scope workable
for one Linux developer.

## Purpose

Make ordinary prices, production capacity, and market demand produce
understandable tradeoffs. Give players and agents enough public information to
tell whether sales are limited by demand, price, inputs, production, storage,
shipping, or outlet capacity. Preserve deterministic simulation and keep this
work headless.

The recent game reviews show why this comes next: the profit objective (1,000,000 cents)
rewards high beam prices in the tested scenario; higher configured chair demand
sometimes fails to increase sales; and aggregate unmet demand obscures which
product or channel is constrained. These are investigation targets, not
confirmed defects or balance conclusions.

## In scope

- Define and document the current B2B and B2C demand calculations, price
  response, demographic quality/price effects, and how fractional demand is
  accumulated.
- Add deterministic per-product and per-channel market accounting sufficient
  to report demand offered, quantity sold, and unfilled demand over a requested
  interval. Do not infer product-specific demand from the current aggregate
  counter.
- Expose diagnostic observations for production and sales constraints using
  existing block reasons, active batches, inventory reservations, inputs, and
  throughput. Keep diagnostics available through the same human and JSONL CLI
  used by players and agents.
- Build reproducible, paired scenario experiments to calibrate demand against
  recipe throughput at ordinary prices and compare price, recipe, and capacity
  choices.
- Update documentation and tests for the resulting market/reporting contract.

## Out of scope

No graphics or engine integration, population simulation, tourism/events,
player-operated retail, extraction industries, land ownership, transport
vehicles/routes, multiplayer, or stock market. Do not tune the win/loss
conditions as part of this milestone. Do not add a special agent-only view.

## Work plan

### 1. Establish a demand-model reference

- Trace the current market calculation in source and document the exact order
  of operations for price, demographic segment, quality, competing offers,
  fractional carry, sales throughput, and product priority.
- Record current values for the built-in scenarios: demand rules, reference
  prices, recipe cycle times, input requirements, inventory capacities, and
  outlet handling limits.
- Resolve discrepancies between the code, `GAME_SUMMARY.md`,
  `GAME_DESIGN_DOCUMENT.md`, and old play reviews. Label historical results by
  scenario and source revision where known; do not silently treat prototype
  prices as final design targets.

### 2. Add trustworthy market accounting

Track per `(channel, product)` at least:

- configured/base demand before offer response;
- price/quality-adjusted potential demand after the current demand rule and
  deterministic fractional carry are applied;
- units sold;
- unmet demand: adjusted potential demand left after eligible outlets have
  served as much as their stock and handling capacity allow;
- the effective demand/price inputs needed to explain the result.

Provide a read-only CLI report, for example `market` or `market <product>`,
with deterministic ordering in text and JSONL. Keep cumulative totals separate
from interval totals and make reset/window semantics explicit. Preserve the
current high-level summary fields for compatibility unless a versioned output
change is deliberately chosen.

Document that current B2C quality premiums affect effective offer ranking and
demand, while sales revenue uses the configured nominal offer price. In a
competitive market, report demand once for the shared `(channel, product)`
market; do not sum the same potential demand once per seller. Keep per-firm
sales as a separate breakdown. If intervals are measured by sampling each
tick, state that explicitly; only persist counters if the player-facing report
needs interval history across save/load.

Add bottleneck evidence that distinguishes at least:

- no market demand at the offered price;
- no sellable inventory;
- outlet handling limit reached;
- production line waiting for inputs;
- output inventory/capacity blocking production;
- a batch currently in progress.

Use the existing simulation state and public observations. Do not add
speculative diagnosis labels when the engine cannot support the conclusion.

### 3. Create calibration scenarios

Use paired deterministic controls from fresh simulations and record initial and
final hashes. Change one factor at a time. Cover:

- chair B2C demand around the current default, including fractional base rates
  where supported;
- ordinary/reference and higher prices on both sides of the reference point;
- Economy, Assemble, and Express chair recipes;
- sufficient versus constrained input supply, storage capacity, and outlet
  throughput;
- the default one-company scenario and the three-company competition scenario.

For each run, capture firm and market-wide profit, cash, units sold by product
and channel, base and adjusted potential demand, unmet demand, production,
purchases, transfers, labor skill, and terminal outcome. Measure blocked ticks
by observing each tick or by adding explicit deterministic counters; do not
infer interval frequency from a single point-in-time module status.
Keep raw results in CSV or another stable machine-readable artifact and write a
short interpretation that separates measurements from hypotheses.

### 4. Decide and implement only supported balance changes

- Use the diagnostic results to identify whether ordinary-price chair sales
  are demand-limited or supply-limited in each built-in scenario.
- Propose candidate demand/throughput settings with explicit effects on player
  choices and objective speed.
- Change one rule at a time. Keep the old behavior as a paired control and add
  focused deterministic regression tests for the selected behavior.
- Do not select a universally “best” price from a single seeded scenario.

## Acceptance criteria

- `status` or a dedicated market report exposes product- and channel-specific
  sold and unfilled-demand figures without overloading the current aggregate.
- A player/agent can inspect why a representative production or sales module
  is blocked using public CLI observations.
- Identical scenario setup and action trace produce identical market reports,
  final state hashes, and terminal outcomes.
- Tests cover demand accumulation, per-product/channel accounting, competing
  offers, demographic/quality effects, throughput limits, and save/load
  continuation for any newly persisted counters.
- Paired calibration runs can distinguish demand-limited from
  capacity-limited outcomes and identify which constraint binds.
- Documentation matches implementation and clearly labels prototype tuning
  versus intended design.
- Existing save compatibility and both human/JSONL CLI contracts are preserved
  or changed with explicit versioning and tests.

## Deliverables

1. A source-backed demand-model reference in `docs/` or the relevant existing
   design document.
2. A product/channel market report available to people and agents.
3. Focused simulation and runner tests for accounting, determinism, and
   persistence.
4. A reproducible calibration matrix with source revision, scenario, hashes,
   and raw metrics.
5. Updated findings and a short follow-on plan based on the measurements.

## Follow-on candidates

After this milestone, reconsider the broader roadmap in order of demonstrated
need: regional population/demographics, factory size and construction costs,
transport routes/vehicles, and then the one-region presentation vertical
slice. Keep consumer retail and the stock market as post-launch expansion
directions; extraction industries remain deferred content.
