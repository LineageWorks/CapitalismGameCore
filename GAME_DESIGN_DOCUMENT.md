# Game Design Document

> **Current technical decision (December 2026):** Develop with Godot and ship
> Linux native first as a solo Linux project. This supersedes the Windows-first,
> Proton, Unreal, and two-developer assumptions retained in portions of the
> original roadmap below. The gameplay and simulation design remains useful;
> use [GAME_SUMMARY.md](GAME_SUMMARY.md) for current project scope.

## Working Title

**Capitalism 3D**

This is a placeholder title and may change later.

## High Concept

A modern 3D business simulation in which the player builds and manages companies within a living economy. Unlike traditional abstract business simulations, production depends on realistic supply chains, logistics, capacity, labor, resources, inventory, and market behavior.

## Player Fantasy

The player should feel like they are:

- Building a small company into an industrial empire.
- Designing efficient production and logistics networks.
- Reacting to shortages, competition, and changing demand.
- Deciding when to vertically integrate and when to outsource.
- Watching factories, stores, vehicles, and infrastructure operate in a living 3D world.

## Core Gameplay Loop

1. Research markets and identify opportunities.
2. Obtain resources, suppliers, financing, and property.
3. Design production and logistics networks.
4. Manufacture and distribute products.
5. Sell manufactured goods into the regional wholesale market.
6. Analyze performance and solve bottlenecks.
7. Expand, automate, merge, compete, or diversify.

## Main Systems

- Companies and subsidiaries
- Raw materials and intermediate goods
- Factories and production lines
- Labor, skills, wages, and automation
- Warehouses and inventory
- Roads, railways, ports, and transportation
- Suppliers, contracts, and procurement
- Regional goods purchasing and wholesale sales
- Pricing, branding, and advertising
- Loans, investment, accounting, and bankruptcy
- Competitors and AI-controlled companies
- Research and technological development
- Regional economies and infrastructure

## Supply Chain and Production Philosophy

The game should represent the physical flow of goods through multiple stages. Products may require raw materials, intermediate components, assembly, packaging, transportation, and storage. The initial release focuses on production and wholesale trade; player-operated retail and detailed consumer behavior are planned as a post-launch expansion candidate.

Production should be affected by:

- Available input materials
- Factory capacity and production-line configuration
- Worker availability and skill
- Equipment condition and maintenance
- Energy and utility costs
- Transport capacity and delivery times
- Storage capacity and inventory levels
- Supplier reliability and contract terms
- Product quality and production efficiency
- Current market prices and profitability

### Factory Pipelines and Trade Points

Factory capacity is measured in cells, up to 20, with building size determining how many are available. Operational modules use one or more cells of that capacity. A module can be a material input point, production machine, inventory, or sales/transfer point; a larger sales module might use two cells.

The pipeline is presented as a connected production flow. Internally, model it as a directed graph of cells rather than a strictly linear list: stored goods may flow to more than one outlet, and a manufacturing unit may require multiple inputs.

Trade points define how goods enter or leave a company facility:

- **B2B market input:** purchases raw or intermediate goods from the regional goods market.
- **B2B sale point:** sells products to external businesses through the wholesale market.
- **Internal sale/transfer point:** supplies another facility owned by the same company.
- **B2C sale point:** sells finished goods into the region's simplified consumer demand system.

Internal transfers move inventory between facilities and do not create consolidated company revenue. The base game uses automatic delivery and preset market behavior. The post-launch Consumer Market expansion can add player-operated stores, control over consumer prices, retail competition, and targeted delivery.

In the initial version, each sales point occupies one cell and can connect to up to two inventory cells. Larger sales modules that occupy two cells can support more connections and throughput as a later factory upgrade. An inventory cell can hold multiple compatible products. Storage type determines what it accepts: generic storage for ordinary goods, liquid storage for liquids, and freezer storage for frozen goods. Product definitions identify their storage requirements and handling size.

A sales point has a configured list of products and a price for each product. It can sell only goods present in its connected inventories. Its total throughput limits how much it can process per simulation tick, even when demand and stock are higher. Measure throughput in handling units so differently sized goods use capacity proportionally. When several products compete for limited throughput, use an explicit priority or a deterministic fair allocation rule. Reservations prevent multiple outlets from selling the same units.

### Three-Factory Example

- **Factory A:** buys logs from the B2B market, manufactures boards or beams, stores output, and can sell through both B2B and internal transfer points.
- **Factory B:** buys cotton from the B2B market, manufactures textile, stores it, and supplies it internally.
- **Factory C:** receives beams from Factory A and textile from Factory B, manufactures chairs, and sells chairs through a B2C point.

The example tests external procurement, multi-input production, shared storage, internal company logistics, and consumer-facing sales without requiring a player-operated supermarket.

## Realism and Accessibility

Realism should create understandable decisions rather than unnecessary complexity. When a factory stops producing, the player should be able to identify the cause, such as missing materials, insufficient transport, worker shortages, equipment downtime, unreliable suppliers, lack of storage, or poor market conditions.

The interface should provide clear explanations, visual indicators, reports, and optional automation tools so that the player can manage both individual operations and a large business empire.

## Distinctive Identity

> A business simulation where the supply chain is something you design, observe, and optimize in the physical world.

## Suggested First Playable Version

The first prototype is a single-player game in one region. It should prove that buying materials, running production, moving goods, and selling output to a wholesale market are enjoyable before the team builds a large 3D world or adds other players.

It should contain:

- One authored region and one player-owned company
- A regional goods market that supplies raw and intermediate materials
- A small multi-factory chain: logs to beams/boards, cotton to textile, then textile and beams to chairs
- Factories built from a size-limited pipeline of up to 20 operational cells
- Storage, B2B market input/sale points, internal transfer points, and a basic B2C sale point
- Automatic deliveries driven by internal requests and regional demand
- Wholesale and local market pricing with financial reports
- Clear explanations for shortages and production bottlenecks

Mining, logging, fisheries, other player-operated resource industries, competitor AI, and multiplayer are later expansions. The first version does not need to simulate hidden mines or logging camps. The regional market can represent outside suppliers.

## Initial Scope Assumptions

- Single-player for the initial game and simulation prototype
- PC-first design
- Modern or near-modern economy
- Sandbox-oriented gameplay
- Real-time simulation with pause and adjustable speed
- 3D world view combined with detailed management interfaces

## Regional Economy and Future Expansion

Each map represents a region with its own economic advantages and geography. Regional market offers can vary by product availability, price, and material grade. For example, one region may have abundant, high-grade timber while another has cheaper timber of lower grade.

In the initial game, the regional market abstracts outside producers and lets the player purchase raw materials and intermediate goods. The player can build downstream production without first building extraction industries.

Future resource-industry expansions could add player-operated sources that use the same regional data: logging camps require forests, fisheries require suitable coastlines, lakes, or rivers, and mines require deposits. These sources could sell into the region's existing goods market. Regional variation therefore has value before extraction gameplay exists.

The product model distinguishes a product from its quality grade. In the current prototype, quality is a tracked 0–100 attribute: output quality is 80% quantity-weighted input-material quality and 20% labor skill contribution. Labor skill itself is uncapped, begins at 50, and increases by one point every 1,000 completed batches; idle time grants no experience. Paid training can raise skill for a fee. Its contribution to the quality formula is limited to the 0–100 range, because product quality itself is bounded. One timber grade and one cotton grade are used initially. B2C consumers now have rich, middle-class, and poor segments with configurable regional shares; their price-quality preferences affect which outlet they buy from. B2B component demand remains price-only.

### Regional Demand Model

The economy should account for demand at the regional level, even before players can operate retail stores. The base game can use aggregate demand to determine how much wholesale and local B2C market endpoints buy from producers. The Consumer Market expansion can later expose stores, local catchments, and more detailed customer-facing decisions.

Regional demand can be derived from a small set of understandable inputs:

- Resident population and broad household or consumer profiles
- Regional preferences for product categories, such as local food and cultural goods
- Tourism potential and seasonal visitor levels
- Scheduled events, such as sports matches or festivals, with attendance and relevant product categories
- Product price and quality grade, interpreted differently by demographic segment

Residents provide steady baseline demand. Tourism adds temporary visitors, while events create short-lived demand changes for relevant categories such as food, drinks, lodging, transport, and merchandise. These should be aggregated by population group or category; individual people do not need to be simulated in the initial game.

The initial deterministic profile uses 20% rich, 50% middle-class, and 30% poor consumers (regional demand rules can configure other shares totaling 100%). The quality premium applied to an offer's effective price is `reference price × segment premium × (100 − quality) / 10,000`: segment premiums are 50% for rich, 20% for middle-class, and 5% for poor consumers. Thus richer groups are more willing to pay for a higher grade, while price dominates more strongly for poorer groups. This is an aggregate market rule, not individual simulation; B2B remains price-only. Expose demographic shares and segment sales in observations so the model can be tuned. The Consumer Market expansion can add store placement, retail operations, customer catchments, branding, population-derived demographics, and more detailed consumer preferences without replacing the regional demand foundation.

### Land, Zoning, and Industrial Areas

Land should matter because facility location affects access to transport, utilities, suppliers, and markets. The recommended model is a set of parcels with explicit ownership and zoning, rather than a detailed simulation of every square meter.

For the first playable world, parcels can be authored in advance and grouped into industrial areas. The regional authority owns available parcels, and some parcels may be listed for sale. The player can buy an empty parcel first, or place a building on eligible state-owned or listed land and have the purchase happen as part of placement. Zoning and parcel size determine which facilities can be built. The UI can make either route straightforward, while the simulation records land ownership and building construction as separate state changes.

Land value should begin as a simple location price based on parcel size, zoning, and access to roads, rail, ports, and utilities. Avoid speculative property markets and constantly fluctuating land prices in the initial game. Those systems add economic complexity without proving the production loop. Industrial areas should offer practical infrastructure and clear constraints, while leaving room for more valuable sites or access tradeoffs elsewhere.

In the early construction model, demolishing a building also returns its parcel to the regional authority through a simple land sale. Keep the parcel record and building record separate so a later version can offer a choice to demolish and retain the land. The exact land resale price can be set when the property economy is designed.

The headless production prototype does not need land ownership yet; it can use fixed facility locations. Add parcel purchase and construction after the production, transport, and regional market loop is stable.

The initial release is single-player. A post-launch Consumer Market expansion is a candidate for adding player-operated supermarkets and other stores, consumer preferences, and retail competition. Its timing and scope remain subject to the base game's release and reception. A future network mode could connect complementary regions and let players trade goods, but multiplayer is not part of the initial prototype or a promised feature. A stock market is also deferred; the initial company and cash model should not include share issuance, trading, or valuation mechanics.

## Open Design Questions

- Should the setting use a real-world, fictional, or near-future economy?
- How much control should the player have over individual production lines?
- Should the game focus on one industry at a time or support many industries from the beginning?
- How detailed should transport routing and traffic simulation be?
- Should the game include campaign scenarios, a sandbox mode, or both?
- What is the intended difficulty and target audience?
- How directly should competitors compete for suppliers, workers, land, and customers?

## Technical Roadmap

**Prototype status.** The headless simulation and CLI are playable. The current
project milestone is the [Godot migration](#phase-2--godot-migration-for-the-existing-game).
The furniture scene has a Blender blockout and a timber factory model ready to
import. [Demand calibration and bottleneck reporting](NEXT_SIMULATION_MILESTONE.md)
tracks further simulation work. The Windows and Proton sections preserve the
earlier platform proposal.

### Current Platform and Engine Direction

The first development and release target is native Linux. The project is
currently a solo effort on Linux, so keep the build, test, packaging, and
content workflows usable from that environment. Windows builds and Proton
validation are deferred until they become a practical project requirement.

Use Godot for the 3D world, presentation, UI, and content workflows. Keep the
existing C++ simulation core separate from Godot scene state and connect it
through a narrow adapter when GUI integration begins. Prefer the smallest
integration that supports Linux builds and preserves deterministic headless
simulation testing. Profile before adding concurrency or complex engine
bindings.

The economy and supply-chain simulation must not depend directly on rendered scene objects. A factory should continue to exist in the simulation even when its 3D representation is unloaded or shown at a lower level of detail.

### Target Architecture

The game should be divided into separate layers:

1. **Simulation Core** — economy, production, inventory, transport, finance, demand, AI, and time progression.
2. **World Layer** — terrain, buildings, roads, vehicles, factories, stores, and visual effects.
3. **Presentation Layer** — UI, camera, reports, notifications, and player interaction.
4. **Platform Layer** — files, input, graphics settings, achievements, cloud saves, and storefront integration.

The simulation core should communicate through stable data structures and events rather than direct references to visual actors. This makes testing easier and reduces the risk that world rendering becomes a performance bottleneck.

### Asset Creation Plan for the Furniture Scenario

The first asset milestone is one industrial block with a timber factory,
a textile factory, a chair factory, and a furniture store. Try a fixed
orthographic camera at an angle. Use simple geometry, shared materials, and
distinct silhouettes that read at the normal play zoom.

| Step | Work | Deliverable and review |
| --- | --- | --- |
| 1. Block out the scene | In Blender, place four building volumes, a ground plane, a road, and a loading yard. Add a simple chair and truck shape as scale references. | One editable scene and a camera preview. All four entrances are visible and each site is recognizable by its shape, sign, or yard props. This can start while Godot builds. |
| 2. Build one pilot model | Make the timber factory from a reusable shell, a loading door, and a log stack. Give the shell a ground-level origin and use a few solid-color materials. | A `.blend` source and a `.glb` export. Once Godot is ready, check scale, orientation, materials, placement, and selection with a simple collision shape. Use this model to settle the export conventions. |
| 3. Finish the building set | Reuse the shell, doors, and loading bays for the textile and chair factories. Add cotton bales or textile rolls for the textile factory and palletized chairs for the chair factory. Give the furniture store a separate storefront with large windows and a clear entrance. | Three factory variants, one storefront, and a small set of reusable yard props. The store and the factories are easy to tell apart from the play camera. |
| 4. Add signs and icons | Make signs and a matching icon set in Inkscape for logs, beams, cotton, textile, and chairs. Use GIMP for decals or texture edits that need raster work. | Editable sources plus simple SVG or PNG exports. Check icon recognition at the actual size used in inventory and shipment views. |
| 5. Assemble the Godot scene | Place the exported assets in one scene with a camera and simple lighting. Add selectable areas and a route overlay with distinct origins and destinations. | A Linux scene where each facility can be selected and the timber and textile routes can be traced to the chair factory, then on to the furniture store. Use a route highlight for the first pass. Add a moving truck if it makes shipment status clearer. |

#### Asset handoff

- Keep editable `.blend`, `.svg`, and layered `.xcf` sources alongside the
  Godot project. Put the `.glb`, `.svg`, and `.png` files used by the game
  inside the Godot project. Use matching names such as
  `timber_factory.blend` and `timber_factory.glb`.
- Use meters for model dimensions. Agree on the building footprint, forward
  direction, and origin with the pilot model. Keep selection shapes and
  facility bindings in Godot so a re-export can replace the visible mesh.
- Build the pilot from ordinary Blender objects or a small Blender Python
  script that lays out editable geometry. Keep the doors, roof, and loading
  bay as named parts so they can be adjusted and reused.
- Review all four facilities together before refining individual models.
  Put factory interiors, machines, workers, and vehicle animation into a
  later pass once they have a role in play.

### Simulation Foundation

Build the simulation around:

- A fixed simulation timestep that is independent of frame rate
- Stable integer IDs for companies, products, facilities, routes, contracts, and shipments
- Integer or fixed-point values for money and important quantities
- Versioned save-game data
- Seeded random number generation for reproducible scenarios
- Event logs for debugging important economic changes
- A clear separation between simulation time and wall-clock time

The simulation should support pause, speed controls, background processing, and future replay or debugging tools. Full multiplayer determinism is not required for the initial release, but reproducible simulation results are highly valuable for testing.

### Data-Driven Content

Products, recipes, factories, resources, technologies, vehicles, markets, and building types should be defined as data rather than hard-coded one at a time.

Each production recipe should describe:

- Required inputs and quantities
- Produced outputs and by-products
- Processing time
- Required equipment and workforce
- Energy and maintenance costs
- Quality and efficiency modifiers
- Waste, spoilage, and storage requirements

This enables rapid balancing, content expansion, scenario creation, and possible mod support later.

### Performance Strategy

The simulation must support a large number of companies, facilities, products, shipments, and consumers without simulating every visual object at full detail.

Use multiple levels of simulation detail:

- **Strategic level:** aggregated production, demand, and transport flows for distant areas.
- **Operational level:** detailed facility, inventory, and shipment simulation for active areas.
- **Visual level:** vehicles, workers, and animations shown near the camera or when relevant to the player.

Performance work should be guided by profiling with large, repeatable test scenarios. Multithreading should be introduced after the data model is stable, with simulation systems designed to minimize unnecessary shared state.

### Windows and Proton Compatibility Requirements

The project should:

- Use the engine's platform abstraction for file paths, input, timing, and windowing.
- Avoid assumptions about drive letters, path separators, registry locations, or case-insensitive filenames.
- Avoid kernel-level software, invasive DRM, and Windows-only middleware unless there is no practical alternative.
- Keep third-party runtime dependencies minimal and package them with the game when permitted.
- Test graphics features through Proton early, especially advanced DirectX features, video playback, shaders, and overlays.
- Provide safe graphics fallbacks and configurable quality settings.
- Keep save files portable and protect them from corruption during interrupted writes.
- Test both keyboard/mouse and controller input through the same input abstraction.

The first Proton milestone should prove that the game can launch, render a playable scene, load and save a game, run the simulation, and exit cleanly. Proton support should then be checked in every major milestone.

### Development and Build Pipeline

The repository should contain:

- Source code and project configuration
- Versioned game data and schemas
- Automated unit and simulation tests
- Reproducible Windows development and release builds
- Separate development, test, and shipping configurations
- Automated validation for data files and production recipes
- Crash reports and diagnostic logs that can be enabled by the player

Recommended build targets are:

- Windows development build
- Windows test build
- Windows shipping build
- Proton smoke-test build

### Testing Strategy

Testing should begin with the simulation core rather than waiting for the 3D world.

- Unit-test accounting, inventory, recipes, capacity, pricing, and transport rules.
- Run scenario tests that simulate months or years of game time.
- Compare seeded simulations against expected results.
- Test save and load at different simulation speeds.
- Run long-duration soak tests for memory leaks and economic instability.
- Test corrupted, old, and interrupted save files.
- Profile large cities and late-game company counts.
- Perform Windows and Proton smoke tests for every milestone build.

### Production Milestones

#### Phase 0 — Technical Decisions and Risk Spikes (incomplete)

- Select the engine and licensing model.
- Define minimum and recommended PC specifications.
- Confirm the Windows rendering path and Proton strategy.
- Create a version-controlled project and automated build.
- Prototype launching, rendering, input, save/load, and logging.
- Test a minimal Windows build through Proton.

**Exit criteria:** the project builds on Windows, launches through Proton, and can save and reload a small test scene.

#### Phase 1 — Headless Simulation Prototype (implemented for current scope; calibration continues)

- Implement simulation time and fixed ticks.
- Add products, recipes, facilities, inventories, companies, money, and basic wholesale demand.
- Implement purchase, production, sale, and accounting flows.
- Use deterministic scenario fixtures and automated tests; introduce seeded
  randomness when stochastic systems are added.
- Run the simulation without loading the 3D world.

**Exit criteria:** a small economy can run for an extended period and produce explainable, repeatable results.

#### Phase 2 — Godot Migration for the Existing Game

Bring the furniture production and recipe competition scenarios to a native
Linux Godot build. The C++ simulation owns game state and rules. A game-owned
GDExtension exposes commands and snapshots to GDScript. Godot Controls and
scenes handle player input and presentation. The CLI and JSONL runner continue
to use the same C++ core for play, automation, and comparison with Godot runs.

| Step | Work | Done when |
| --- | --- | --- |
| 1. Start the Godot project | Create `godot/project.godot` and a small scene with a fixed angled camera. Import `godot/assets/models/timber_factory.glb` to check orientation, scale, and selection. Start with the local Linux editor reported as `4.8.rc.custom_build.40be60ed7`. Record the tested version and accept an external `GODOT_BIN` path in tooling. | The project opens on Linux and the timber factory can be selected. |
| 2. Connect the C++ core | Pin compatible `godot-cpp` bindings and add an optional CMake extension target that links `simulation_core` with position-independent code. Expose scenario start, advancing a bounded number of ticks, and reading a snapshot and state hash. | The Godot scene can start the furniture scenario, advance 100 ticks, and match the CLI's state hash. The headless CMake build works on its own. |
| 3. Play the furniture scenario | Add three factories and a separate furniture store to the scene. Bind selection to simulation IDs and use simple models for the other buildings. Show cash, stocks, production status, shipment routes, and sales. Add pause, step, and speed controls, then wire pricing, recipe changes, module toggles, training, and the existing preset expansion action. | A player can follow timber and textiles into chairs, see the store make consumer sales, and change the operation from the UI. Rejected actions and terminal outcomes explain what happened. |
| 4. Add scenario selection and saves | Add the recipe competition scenario using the same simulation adapter and panels. Use a simple facility list or repeated models for the three firms. Use Godot's user data directory for named save slots and the core's existing serializer. Write saves through a temporary file and replace the live state only after a successful load. | Both built-in scenarios are selectable. A save made during production or shipment restores the same state hash, and a CLI save can be loaded in Godot. |
| 5. Export and verify Linux | Build the extension for the Linux export and use export templates compatible with the pinned editor. For the source-built editor, build templates from the same engine revision if needed. Verify launch, scenario selection, ticking, and save/load from the exported build. | The exported game completes the furniture loop using the packaged runtime and extension. It runs independently of local editor and build paths. |

Keep the first bridge small. Send player actions through the existing core
methods and return the data needed by the visible panels. Advance the
simulation in whole ticks in bounded batches. The camera and animations can
update between ticks. Compare hashes after a short sequence of identical
actions and after save/load in both front ends. Finish the migration with Godot
Controls. A future reusable Plainroot bridge belongs in `plainroot-game`.

#### Phase 3 — Core Game Framework

- Add world generation or authored regions.
- Add construction, property, workforce, maintenance, utilities, and research.
- Add multiple markets and regional differences.
- Add camera controls, reports, notifications, and scalable simulation speed.
- Establish visual and simulation level-of-detail systems.

**Exit criteria:** the main gameplay loop works in a complete small region with stable performance.

#### Phase 4 — Content and AI Expansion

- Expand industries, products, buildings, transport types, and technologies.
- Improve competitor decision-making and long-term planning.
- Add campaign scenarios and sandbox configuration.
- Add balancing tools, economic charts, and content validation.
- Expand Proton testing across supported hardware profiles.

**Exit criteria:** the game has enough content for a meaningful campaign or extended sandbox session.

#### Phase 5 — Early Access or Public Prototype

- Lock the minimum feature set.
- Improve onboarding and tutorials.
- Add crash reporting, diagnostics, and player feedback workflows.
- Optimize late-game simulation and save/load times.
- Run compatibility testing on representative Windows and Proton systems.

**Exit criteria:** new players can understand the game, complete the main loop, and recover from common economic problems without developer intervention.

#### Phase 6 — Release Preparation

- Stabilize saves and publish a save-version migration policy.
- Complete localization, accessibility, controller support, and graphics options.
- Finalize storefront, achievements, cloud-save, and update workflows.
- Perform regression, performance, security, and compatibility testing.
- Publish a supported Proton configuration and known-issues list.

### Technical Risks to Track

- The simulation becoming too expensive at high game speeds.
- The 3D world consuming development time without improving decisions.
- Economic systems producing runaway inflation, shortages, or dominant strategies.
- Save files becoming incompatible as systems evolve.
- Graphics features working on Windows but failing or performing poorly through Proton.
- Too many individually simulated vehicles, workers, or consumers.
- Overly complex systems becoming difficult for players to understand.

### First Engineering Priority

The first implementation should be a headless supply-chain simulation with automated tests, followed by a small visual vertical slice. The project should prove that production, logistics, demand, and financial decisions are fun before investing heavily in a large detailed 3D world.
