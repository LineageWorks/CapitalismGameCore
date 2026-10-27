# Simulation Core Draft

> **Historical planning draft.** This records the initial delegated design
> review and predates many implemented systems. Its deferred lists, milestones,
> and backlog describe the prototype at that time; do not use them as current
> status. See [GAME_SUMMARY.md](GAME_SUMMARY.md),
> [NEXT_MILESTONE.md](NEXT_MILESTONE.md), and
> [NEXT_SIMULATION_MILESTONE.md](NEXT_SIMULATION_MILESTONE.md) for current
> direction and status.

## Review Status

This document records the reviewed findings from a delegated planning task assigned to GPT-6-Astra.

**Review verdict:** Approved as the starting direction, with scope and implementation clarifications below.

The central recommendation is sound: build the economic simulation as a mostly engine-independent C++ core, validate it with a command-line scenario runner, and connect it to Unreal Engine only after one complete supply chain works.

## Executive Recommendation

Start with one deterministic, single-player scenario in one region:

> Regional B2B market → Factory A (wood products) → internal transfer → Factory C (chair assembly) → local B2C sell point

Factory B supplies textile to Factory C. The scenario exercises both external procurement and internal company transfers.

Example product flow:

- Factory A buys logs from the B2B market, makes boards or beams, stores them, and can sell to the B2B market or internally.
- Factory B buys cotton from the B2B market, makes textile, stores it, and sells only internally.
- Factory C receives beams from A and textile from B, makes chairs, and sells through a simple local B2C point.

The first implementation should support configurable production cells, market purchases, storage, internal transfers, wholesale and basic local sales, cash, bottleneck reporting, and save/load. The B2B and B2C markets are abstract endpoints. The prototype does not need logging camps, hidden extraction simulation, player-operated stores, or individual consumers.

The first success criterion is:

> A player can operate a profitable chain, deliberately create a shortage or transport bottleneck, understand the cause, and recover from it.

This three-factory chain is a test fixture, not a final decision about the game's industries. This initial prototype is single-player and uses one region.

## Factory Cells and Production Graph

### Provisional Cell Rule

Each factory is configured from operational modules placed within a cell budget. A factory has a hard maximum of 20 cells; building size determines its available cell count up to that cap. Modules use one or more cells: examples include a B2B input point, manufacturing unit, inventory, B2B sale point, internal sale point, or B2C sale point. A larger sales point may use two cells.

The UI can lay cells out as a readable pipeline, but the simulation should represent product flow as a directed graph. Factory A's storage needs to feed both an external B2B outlet and an internal outlet, while Factory C's manufacturing unit needs inputs from two other factories. A strict one-dimensional chain would make these cases awkward.

Each module should have explicit input/output product constraints, capacity or throughput, footprint, and connections. A manufacturing cell references a recipe. An inventory cell owns mixed-product inventory. Market cells handle purchases or sales. A sale point has no inventory of its own and connects to one or more inventory cells. An internal sale point creates a company transfer request rather than a public-market transaction.

### Inventory and Sales Rules

- An inventory cell can hold multiple products when its storage type supports them.
- Initial storage types are generic storage, liquid storage, and freezer storage.
- Each product definition declares storage compatibility and handling size.
- In the initial version, each sales/transfer cell requires at least one and allows at most two inventory connections; it has no independent stock.
- The initial sales point may draw from two inventory cells in the same facility.
- A sales cell has an allowed product list and a configured price for each product it sells.
- A sales cell can sell only eligible stock available across its connected inventories.
- Each sales cell has a maximum throughput per simulation tick, measured in handling units. Product quantity consumes throughput according to its handling size.
- In a later version, a larger sales module may occupy two factory cells, expose more than two inventory connection slots, and have higher throughput. Exact limits are configuration and balance values.
- When several products are eligible at once, use explicit product priorities or a deterministic fair allocation rule so list order does not accidentally determine sales.
- Demand, available stock, and sales-cell throughput jointly limit sales each tick.
- Inventory reservations prevent multiple sales points connected to the same inventory from selling the same units.

For internal transfers, the transfer point controls eligible products and flow capacity. A configured transfer price may support facility-level reports later, but internal movement does not create consolidated company revenue.

### Trade and Accounting Rules

- B2B input points purchase raw and intermediate goods from the regional goods market.
- B2B sale points sell goods to outside businesses through the wholesale market.
- Internal sale points supply facilities owned by the same company.
- Internal transfers move inventory and may incur delivery costs, but do not create consolidated company revenue. Facility-level transfer pricing can be added later if needed.
- A B2C sell point uses simple regional demand and preset market behavior in the base game. It is an abstract outlet, not a player-operated store.
- The Consumer Market expansion may add store ownership, active price control, retail competition, and targeted delivery.

The B2C outlet should buy according to local demand. B2B and internal outlets give players other destinations for their output. If the design later requires guaranteed disposal of all surplus, add an explicit low-price clearance outlet rather than silently treating consumer demand as unlimited.

## Regional Market Direction

The initial game should let the player buy raw materials and intermediate goods from an abstract regional goods market. The market is an economic boundary, not a hidden collection of simulated mines, forests, fisheries, or factories.

For the first prototype:

- Use one region and one regional market.
- Keep market prices fixed and explicit in scenario data.
- Allow the market to supply the test chain's logs through the existing purchase and delivery flow.
- Keep the product's quality fixed; do not add grade-dependent production yet.
- Describe current market supply as abstract/external. Finite market stock and price movement can be added after the core chain is working.
- Sell finished goods to an abstract wholesale buyer, not through a player-operated store.

Future regional data may describe product availability, price, quality grade, forests, mineral deposits, farmland, coastlines, lakes, rivers, and port access. Regional market offers can use those advantages before resource industries are playable. Later resource-industry content can add player-operated sources—such as logging camps, mines, or fisheries—that produce the same product definitions and sell into or ship through the regional economy.

Keep product identity separate from future grade and origin data so that a later quality system can distinguish, for example, high-grade timber from lower-grade timber without creating unrelated product types. This is an extension point, not a requirement for the first implementation.

Multiplayer trade between regions is a possible future direction, not part of the current scope. The stock market is also deferred to a later expansion; the current prototype only needs company ownership and cash.

## Land and Facility Sites

### Recommended Direction (Provisional)

Include land ownership and industrial areas in the eventual playable game, because location can create useful choices around transport, utilities, suppliers, and market access. Keep it parcel-based; do not simulate land as a continuous property market.

- Use authored parcels grouped into industrial and other zones.
- The regional authority owns unpurchased land in the initial single-player game.
- The player can purchase a parcel before construction, or place a facility on eligible state-owned or listed land and purchase the parcel as part of placement.
- The simulation keeps parcel ownership and building state separate even when the UI bundles acquisition and construction.
- Start land value as a mostly static parcel price affected by size, zoning, and infrastructure access.
- Defer speculative pricing, property trading, rent markets, and AI land competition.

For the early construction version, demolishing a facility also sells the parcel back to the regional authority. Preserve parcel ownership as separate state so a later version can let the player demolish and retain the land. The resale price and any fees remain design decisions for the property milestone.

Do not add land ownership to the current headless production slice. Use fixed facility locations until production and logistics are stable; then add parcels and construction as a separate milestone. This keeps land strategic in the game design without expanding the first simulation prototype.

### Consumer Market Expansion

The initial release should focus on basic production and sales into abstract wholesale and local B2C market endpoints. These markets respond to production by buying up to their demand at the offered price; output that is not sold remains in producer inventory and can fill storage. Initial demand and price rules should be simple and deterministic.

A post-launch Consumer Market expansion is a candidate for player-operated supermarkets and other stores, detailed consumer demand and preferences, retail pricing, and competition for customers. It is a possible follow-up after release, not a dependency for the base game's production loop.

The base simulation should have aggregate regional demand behind both wholesale and local B2C buyers. Model demand inputs separately from store gameplay so this foundation can later support the Consumer Market expansion.

Initial demand inputs may include:

- Resident population and a small number of aggregate household profiles.
- Regional preference multipliers for product categories, including food and cultural goods.
- Tourism attraction and seasonal visitor levels.
- Scheduled events with expected attendance and relevant demand categories.
- Price response, and later product grade or quality response.

Residents create steady demand. Tourists add time-varying demand, and sports events or festivals can temporarily increase demand for related categories such as food, drinks, lodging, transport, and merchandise. Calculate demand from aggregate counts and category multipliers; do not simulate individual consumers in this scope.

For the current furniture prototype, retain a deterministic scenario demand fixture. The next demand-system step can replace per-facility fixed demand with a regional demand profile while preserving the wholesale and B2C market boundaries. Keep the source of each demand change inspectable so players can see whether population, regional preference, tourism, an event, price, or quality affected sales.

## Review Changes to Astra's Plan

### Accepted

- Keep the simulation independent from Unreal Actors and rendered objects.
- Use a fixed simulation tick and explicit `Step()` calls.
- Use integer or fixed-point values for economic quantities and money.
- Use stable IDs and deterministic processing order.
- Model reservations explicitly for inventory and storage capacity.
- Start with one player company, one region, an abstract goods market, and an abstract wholesale buyer.
- Use deterministic aggregate regional demand feeding wholesale sales; defer retail operations and individual consumers.
- Test a headless simulation before building the 3D presentation.
- Run the same scenarios on Linux and Windows and compare canonical state hashes.
- Keep the first version single-threaded until profiling proves a need for parallelism.
- Keep the Linux developer on Linux and use the Windows machine for authoritative Windows packaging.

### Modified

- The one-minute tick is provisional. The tick must be configurable at the scenario level, but the first fixture should use one simulated minute to make timing easy to inspect.
- JSON is acceptable for initial definitions, but the parser must live outside `SimulationCore`. The serialization library or Unreal JSON module should be selected only after the build/linkage spike.
- The initial benchmark of 1,000 production lines and 10,000 shipments is a stress test, not a performance target or minimum supported scale.
- `UWorldSubsystem` is a suitable Unreal owner for the simulation instance, but the integration should be confirmed during the Unreal linkage spike rather than assumed before the first prototype.
- The first standalone runner may use a small project-local build target. Do not introduce a large build-system abstraction until the shared-source workflow is proven.

### Deferred in the original first slice

At the time of this original plan, the following systems were excluded from the
first simulation slice. Some have since been implemented in prototype form;
this list is historical, not a statement of current implementation status.

- Individual workers and skill progression
- Equipment failures and maintenance
- Traffic simulation and road construction
- Research and technology trees
- Loans and complex accounting
- Competitor AI
- Multiple regions
- Spoilage and perishability
- Product quality
- Dynamic ownership transfers and complex contracts
- Individual consumers
- Full world generation

The original plan proposed revisiting these systems after the first chain
proved understandable and enjoyable. Current implementation status is
documented in [GAME_SUMMARY.md](GAME_SUMMARY.md).

## Architecture

The source should be divided into these layers:

| Layer | Responsibility | Unreal dependency |
|---|---|---|
| `SimulationCore` | State, commands, ticks, production, inventory, logistics, cash, demand | None if practical |
| `SimulationIO` | Definitions, validation, save/load, state hashing | Prefer minimal dependency |
| `SimulationRunner` | Scenario execution, reports, benchmarks, automated tests | None or runner-only |
| Unreal adapter | Tick scheduling, command translation, snapshots, Actor mapping | Unreal |
| Unreal presentation | Actors, UI, camera, animations, input | Unreal |

`SimulationCore` should not contain `AActor`, `UObject`, widgets, rendering code, world coordinates, or direct references to visual objects. Avoid using Unreal-specific types in the core unless a later profiling result proves the dependency necessary.

The same core source must be compiled for both the standalone runner and the Unreal project. Do not maintain separate Linux and Windows implementations.

### Initial API Shape

```cpp
CommandResult Submit(const CommandEnvelope& command);
void Step();                         // Exactly one simulation tick
Snapshot BuildSnapshot() const;
StateHash ComputeStateHash() const;
```

Commands should carry:

- The requested execution tick
- A monotonic sequence number
- A command type
- Validated arguments

Commands are the only way for UI or gameplay code to change authoritative simulation state. Rejected commands return structured reasons that the UI can display.

Snapshots are read-only presentation data. Unreal Actors may be created, destroyed, streamed, or simplified without changing the economic state.

## Initial Domain Model

### Definitions

- `ProductDefinition`: stable key, quantity unit, storage compatibility, handling size, optional display data.
- `RecipeDefinition`: inputs, outputs, duration, processing cost, supported facility type.
- `FacilityDefinition`: size and maximum cell count, cell compatibility, storage and throughput limits.
- `RegionalMarketDefinition`: available products and input prices for the region.
- `MarketDemandDefinition`: category demand, local B2C demand, wholesale demand, and price response.
- `VehicleDefinition`: cargo capacity and route constraints.

### Factory Cell Types

- `B2BInputCell`: purchases a configured product from the regional goods market.
- `ManufacturingCell`: runs a recipe with one or more required inputs and outputs.
- `InventoryCell`: stores a mix of compatible products, with a storage type and capacity.
- `B2BSaleCell`: initially sells configured products from one or two connected inventory cells to the wholesale market.
- `InternalSaleCell`: initially requests delivery of configured products from one or two connected inventory cells to another company facility.
- `B2CSaleCell`: initially sells configured products from one or two connected inventory cells through the simplified local consumer-demand outlet.

Later versions may add larger sales modules with multi-inventory connections and higher throughput.

Each factory has at most 20 cells; building size sets the available cell budget. Modules declare their cell footprint. Connections form a directed graph, even if the editor presents it as a pipeline.

### Runtime Entities

- `Company`: stable ID and cash balance.
- `Facility`: company ID, location/node ID, building size, cells, and cell connections.
- `FactoryCell`: stable cell ID, type, configuration, inventory where relevant, and blocking status.
- `Inventory`: mixed product stock, product reservations, storage type, free capacity, and capacity reservations.
- `ProductionLine`: recipe, enabled state, active batch, and blocking reason.
- `ProductionBatch`: consumed inputs, reserved output capacity, finish tick, and output quantities.
- `Route`: origin, destination, and deterministic travel duration.
- `Truck`: capacity, current route state, cargo, and next available tick.
- `Shipment`: cargo, origin, destination, truck, dispatch tick, and arrival tick.
- `TradePolicy`: market purchase, wholesale sale, internal transfer, or local B2C sale configuration.
- `CashTransaction`: tick, company, signed amount, category, and related entity.

For the first slice, all internal facilities belong to the single player company. B2B purchases and B2B/B2C sales cross explicit market boundaries. Internal transfers stay within the company and are not consolidated revenue. Ownership transfers between companies, credit, stock trading, and contract settlement are later features.

## Numeric Rules

- Use signed 64-bit integers for money in minor currency units.
- Use integer quantities with an explicit scale per product.
- Use integer ticks for durations and schedules.
- Use checked arithmetic and reject overflow.
- Do not use floating point for money, inventory, production quantities, or time decisions.
- Floating point is acceptable for rendered positions and visual interpolation.

Keep storage units and product units explicit. A recipe must not combine incompatible units without a defined conversion.

## Time Model

The core must never read wall-clock time. Unreal or the runner requests a number of simulation steps.

Initial assumption:

- One simulation tick represents one simulated minute.
- Production and travel durations must be at least one tick.
- The tick duration is a scenario setting and can be changed later without changing the core API.

### Tick Order

Use and document this initial order:

1. Apply commands scheduled for the current tick in sequence order.
2. Complete shipments whose arrival tick has been reached.
3. Complete production batches whose finish tick has been reached.
4. Process scheduled external deliveries and wholesale/local-market purchases.
5. Evaluate replenishment policies and dispatch eligible shipments.
6. Start eligible production batches.
7. Publish diagnostics and metrics.
8. Advance the simulation tick.

This means goods arriving during a tick can be available to later operations, but a newly started operation cannot also finish during that same tick.

Pause means no ticks are processed. Speed controls change how many ticks are requested, not the meaning of a tick. If the machine cannot process the requested number of ticks in time, slow the effective simulation speed rather than skipping economic ticks.

The first implementation is single-threaded. Preserve a clean command/snapshot boundary so systems can be profiled and parallelized later.

## Production Rules

Starting a production batch is atomic:

1. Confirm the line is enabled and idle.
2. Confirm all required inputs are available.
3. Confirm output storage capacity can be reserved.
4. Confirm the company can pay the processing cost.
5. Consume or reserve the inputs according to the chosen rule.
6. Reserve output capacity.
7. Debit the processing cost.
8. Create the active batch.

For the first slice, consume inputs when the batch starts and track them inside the batch's state. On completion, convert the batch to output stock and release the reserved capacity.

Disabling a production line prevents new batches but does not cancel an active batch.

Every blocked line should expose a reason such as:

- `MissingInput`
- `OutputStorageFull`
- `InsufficientCash`
- `Disabled`
- `NoAvailableTransport` where applicable

The reason should include the affected product, required amount, and currently available amount when relevant.

## Inventory and Capacity Rules

Distinguish between:

- Physical stock
- Stock reserved for an operation
- Free stock available to new operations
- Capacity reserved for future arrivals or production output

Reject:

- Negative quantities
- Inventory overdraws
- Storage overflow
- Invalid product units
- Double release of a reservation
- Arithmetic overflow

For the first slice, reserve destination capacity when a shipment is dispatched. This makes commitments visible and avoids two shipments promising the same storage space. It is intentionally conservative and should be revisited after playtesting.

## Logistics Rules

Dispatch should be atomic:

1. Select an available truck.
2. Confirm source cargo is available.
3. Confirm destination capacity can be reserved.
4. Remove or reserve source cargo.
5. Assign the truck.
6. Create the shipment with deterministic departure and arrival ticks.

Arrival converts the destination reservation into physical stock. The truck remains unavailable until its modeled return journey completes.

Begin with fixed routes and deterministic travel times. Unreal truck Actors interpolate the trip for presentation; the simulation owns the authoritative shipment state.

Replenishment must account for:

- Current destination stock
- Stock already reserved for operations
- Committed inbound shipments
- Already-issued requests

This prevents a policy from ordering the same shortage repeatedly.

## Regional Purchasing and Wholesale Sales

Regional market purchases debit cash and create delayed inbound deliveries. If a purchase fails, no partial state change should remain. In this first draft, market supply is abstract and prices are fixed by the scenario; finite market stock and price movement are later simulation steps.

An abstract wholesale market and a simple local B2C sell point buy manufactured goods directly from a facility up to deterministic aggregate demand. The offered price affects requested volume. Goods not sold remain in facility storage, so production can create a storage bottleneck. These are market endpoints, not player-operated shops or simulations of individual shoppers.

Player-operated shops, supermarkets, consumer preferences, and retail competition are deferred to a possible post-launch Consumer Market expansion. The stock market is a separate later expansion and is not part of this prototype.

Track the following for reports and debugging:

- Imports
- Exports
- Production transformations
- Sales
- Cash transactions
- Unmet demand
- Blocking events

The first reports should distinguish cash flow from profit. Full inventory valuation and cost-of-goods-sold accounting should be added later.

## Data and Persistence

Use human-readable definition files for the first fixtures. JSON is an acceptable initial format, but parsing and validation must remain outside the core state machine.

Validate:

- Unique stable content keys
- Valid references
- Positive capacities, quantities, and durations
- Compatible units
- Valid initial cash and inventory
- Valid routes and ownership
- Schema versions
- Numeric bounds

Keep content definitions separate from runtime state.

Save data should include:

- Save schema version
- Content fingerprint
- Current simulation tick
- Next-ID counters
- Company cash
- Inventory and reservations
- Active production batches
- Shipments and truck states
- Queued commands
- Random-generator state when randomness is introduced

The initial version may reject unsupported save versions clearly instead of implementing migration immediately. Saves should use temporary files and safe replacement to reduce corruption risk.

## Unreal Integration Plan

Use a world-scoped simulation owner, such as a `UWorldSubsystem`, if the initial integration confirms it fits the project's lifecycle.

The Unreal adapter is responsible for:

- Loading definitions and scenarios
- Scheduling simulation ticks
- Translating UI actions into commands
- Receiving read-only snapshots
- Mapping simulation IDs to optional Actors
- Rebuilding visual state after loading a save

Blueprints may handle UI and presentation. Economic rules remain in C++.

Important invariants:

- Destroying a visual truck does not delete its shipment.
- Unloading a factory Actor does not pause its production.
- Camera distance changes visual detail, not economic detail.
- Loading a save reconstructs presentation from simulation state.

Do not implement strategic/operational simulation level-of-detail until the single-fidelity model has been benchmarked. Different simulation fidelities can produce different economic results and make debugging much harder.

## Cross-Platform Workflow

The Linux developer should remain on Linux.

- Pin the exact Unreal Engine release and plugin versions.
- Compile and test `SimulationCore` on Linux and Windows.
- Keep the authoritative Windows packaging workflow on the Windows machine.
- Run the packaged Windows build through Proton on Linux.
- Compare Linux and Windows scenario hashes.
- Treat native Linux editor testing and Proton packaged-build testing as separate checks.
- Use Git LFS for binary Unreal assets.
- Avoid case-sensitive filename mistakes and absolute platform-specific paths.
- Keep Windows-only plugins out of the core dependency chain.

Suggested division of work:

- **Linux developer:** core state, time, production, inventory, deterministic scenarios, and cross-platform core tests.
- **Windows developer:** Unreal adapter, Windows packaging, logistics presentation, UI, and package smoke tests.
- **Both developers:** domain contracts, save format, scenario acceptance, and code review.

This division is flexible; neither developer should become the only person who understands the economic model.

## Testing Strategy

### Unit Tests

Test:

- Reservation and release
- Capacity overflow
- Inventory overdraw rejection
- Production blocking reasons
- Exact batch completion ticks
- Competing storage reservations
- Shipment arrival and truck return timing
- Purchase affordability
- Inventory-limited sales
- Unmet demand
- Checked arithmetic

### Scenario Tests

Create deterministic scenarios for:

1. A functioning profitable chain.
2. Supplier interruption and recovery.
3. Insufficient trucking capacity.
4. Full downstream storage.
5. Exhausted company cash.
6. Save during production.
7. Save during transit.

### Determinism and Persistence

The same scenario and command stream must produce the same canonical state hash on Linux and Windows.

Canonical hashing must:

- Sort state by stable IDs.
- Avoid raw struct-memory hashing.
- Avoid unordered-container iteration order.
- Use a documented integer representation.

After loading a mid-operation save, the simulation must reach the same state as an uninterrupted run.

### Performance

Run an initial stress scenario around 1,000 production lines and 10,000 active shipments. Record tick time, memory, and save/load time on named hardware. Use the results to set real performance budgets.

Do not optimize by skipping economic ticks. First profile the single-threaded model, then optimize the highest-cost systems.

## Original Milestones and Backlog (historical)

### M0 — Shared Build and Platform Spike

Estimated duration: 2–4 working days.

- Create the shared project and source layout.
- Compile a trivial standalone core on Linux and Windows.
- Link the same core source into Unreal.
- Create a minimal Windows package.
- Launch that package through Proton.
- Confirm logging, input, save path, and clean shutdown.

Exit condition: both developers can build the same tiny simulation and the Windows package launches through Proton.

### M1 — Deterministic Production Cells

Estimated duration: 4–6 working days.

- Implement stable IDs.
- Implement commands and fixed ticks.
- Implement definitions and validation.
- Implement companies, cash, products, recipes, facilities, cell limits, inventories, and batches.
- Add canonical state hashing.
- Add unit tests and one headless scenario.

Exit condition: a manufacturing cell runs a recipe with correct inputs, outputs, capacity, cash, and blocking reasons; invalid cell connections are rejected.

### M2 — Three-Facility Trade and Production Chain

Estimated duration: 5–8 working days.

- Add Factory A wood processing and Factory B textile production.
- Add B2B input and sale cells connected to the regional goods market.
- Add storage cells and internal sale/transfer cells.
- Add Factory C with two inputs, textile and beams, and chair production.
- Add the simple local B2C sell point and demand-based sales.
- Add automatic deliveries, transport capacity, and bottleneck reports.
- Add diagnostic reports.

Exit condition: the three-factory chain runs end to end; market purchases, internal transfers, wholesale sales, local demand, and bottlenecks are visible and understandable.

### M3 — Persistence and Robustness

Estimated duration: 3–5 working days.

- Add versioned save/load.
- Save during production and transit.
- Add failure and recovery scenarios.
- Add long-run soak testing.
- Run Linux/Windows hash comparisons.
- Run the initial stress benchmark.

Exit condition: save/reload matches uninterrupted simulation and no known invariant violations remain.

### M4 — Minimal Unreal Playable Slice

Estimated duration: 5–8 working days.

- Add camera and world representation.
- Add factory, storage, trade-point, and truck Actors.
- Add pause and speed controls.
- Add commands from UI.
- Add inventory, shipment, cash, and bottleneck inspection.
- Add save/load through the Unreal interface.
- Run the same scenario as a Windows package through Proton.

Exit condition: the player can operate, diagnose, and recover the chain in the 3D world.

## Initial Priority Backlog

### P0

- Record tick order, units, ownership rules, trade boundaries, and exclusions.
- Create `SimulationCore`, `SimulationIO`, and `SimulationRunner` targets.
- Prove shared-source Linux/Windows compilation.
- Prove Unreal linkage and Proton launch.
- Implement definitions and validation.
- Implement commands, ticks, IDs, and state hashing.
- Implement inventory and reservations.
- Implement batch production.
- Implement shipment and truck lifecycle.
- Implement external purchases, demand, and cash journal.

### P1

- Implement replenishment policies.
- Add scenario reports and failure cases.
- Add versioned save/load.
- Add Unreal controls and inspection UI.
- Run cross-platform and performance acceptance tests.

## Risks and Review Findings

### Scope Risk

The main GDD describes a full economic simulation. The first implementation must remain one chain, one region, one company, and a small number of products. Adding more content before validating the core loop will make debugging and balancing expensive.

### Double-Counting Risk

The most serious correctness risk is counting goods or storage capacity twice while they are in production, reserved, or in transit. Explicit reservations and atomic transitions are more important than visual detail.

### Ordering Bias

Stable processing order can favor lower-ID facilities when resources are scarce. Accept this for the prototype, document it, and revisit allocation fairness when independent competing companies are introduced.

### Determinism Risk

Cross-platform differences can come from floating-point economics, integer overflow, unordered iteration, and unspecified random behavior. Avoid randomness initially and use canonical sorted state for test hashes.

### Unreal Coupling Risk

If the simulation is implemented directly through Actors and Blueprints, headless testing and large-scale simulation will become difficult. Keep the economic model in ordinary C++ and treat Unreal as the runtime and presentation layer.

### Platform Risk

Windows packaging, Linux editor development, and Proton execution are different validation paths. Test all three early and keep dependencies portable.

## Decisions Required Before Implementation

- Exact Unreal Engine version and whether both developers use the launcher build or matching source builds.
- The standalone core build target and test framework.
- Initial JSON and save serialization library.
- Exact product quantity scales and storage units.
- Whether source inputs are consumed at batch start or held as reservations until completion.
- Whether the first wholesale demand cycle is hourly, daily, or another interval.
- The initial camera/world representation for the Unreal vertical slice.
- The first parcel zoning, size, infrastructure-access, and land-price rules when the construction milestone begins.

These decisions should be made during M0, but none should expand the first-slice scope.
