# Game Summary

## Game Concept

A modern 3D business and production simulation inspired by classic economic simulators. The player builds companies and production networks, manages material inputs and manufacturing, moves goods between facilities, and responds to regional market conditions.

The central design goal is to make supply chains visible and understandable: players should be able to see where materials come from, how products are made, where inventory is stored, and why production or sales are blocked.

## Current Scope Direction

- Initial game: single-player, one region.
- Initial platform: native Linux.
- Engine: Godot.
- Current team: one developer working on Linux. The plan should fit a solo workflow.
- Keep the existing C++ simulation core headless and engine-independent where practical; connect it to Godot through a small, stable interface after the simulation loop is ready for GUI play.
- Focus the base game on production, inventory, internal company transfers, logistics, and simple market outlets.

## Production and Factory Model

Factories are assembled from operational modules placed within a cell budget. A building's size determines its available cells, up to a maximum of 20. The interface may show a pipeline, while the simulation should represent connections as a directed graph so products can branch and recipes can use multiple inputs.

Planned module types include:

- B2B market input points for purchasing materials
- Manufacturing units that run recipes
- Inventory units
- B2B sale points
- Internal company transfer points
- B2C sale points for simple local consumer demand

The initial sales point occupies one cell, connects to one or two inventory units, lists which products it can sell, sets a price per product, and has a maximum throughput per simulation tick. A later two-cell sales module may support more inventory connections and higher throughput.

Inventory can contain multiple compatible products. Planned storage types are generic storage, liquid storage, and freezer storage. Product definitions should specify storage compatibility and handling size. Throughput should use handling units so differently sized products consume capacity proportionally.

## Example Production Network

1. **Factory A** buys logs from the B2B market, makes boards or beams, stores them, and can sell through B2B and internal transfer points.
2. **Factory B** buys cotton from the B2B market, makes textile, stores it, and supplies it internally.
3. **Factory C** receives beams from Factory A and textile from Factory B, makes chairs, and sells them through a B2C point.

Internal transfers move goods within the company. The prototype supports configurable delivery costs per handling unit; those costs are charged to the company when a shipment is dispatched. Transfers do not count as consolidated company revenue. Optional facility-level transfer prices remain a later design question.

## Markets and Demand

The design distinguishes three functions:

- **Regional goods market:** supplies raw and intermediate goods to businesses. Mining, logging, fisheries, and similar extraction are not required in the initial game.
- **Wholesale/B2B market:** buys products from the player's sale points according to demand and price.
- **Local B2C sell point:** provides a simple way to sell finished goods into regional consumer demand without requiring a player-operated store.

The base game should use simple, automatic market behavior. The current prototype uses the continuous demand curve `base demand × (2 × reference price) / (reference price + effective offer price)`; fractional demand carries across ticks. In B2C, quality changes the effective offer price by demographic segment. The cheapest effective offer sets potential demand for that segment and is served first; equal-price sellers rotate priority deterministically. Sale and internal-transfer cells share handling throughput across products, with product priority rotating by tick. These are prototype rules, not a final economic model. A possible post-launch Consumer Market expansion could add player-operated supermarkets and other stores, more control over consumer prices, retail competition, customer catchments, and targeted deliveries. The timing and scope remain subject to the base game's release and reception.

Regional demand should be aggregated rather than simulating individual people. Demand can eventually reflect resident population, household profiles, cultural and food preferences, tourism potential, seasonality, and scheduled events such as sports matches or festivals. These factors can influence wholesale and B2C demand while remaining inspectable by the player.

## Regional Variation and Future Expansions

Maps can have different advantages: material availability, price and quality, population, preferences, transport access, forests, mineral deposits, farmland, coastlines, lakes, rivers, and tourism potential.

Future resource-industry content can use these same regional properties. For example, logging uses forests, fisheries use suitable coastal or inland waters, and mining uses deposits. A later multiplayer mode could connect complementary regions and enable trade; multiplayer is not part of the initial scope.

A stock market is a separate late expansion direction. The initial simulation needs companies and cash, but not share issuance, stock trading, or public-company valuation.

## Land and Building Ownership

The eventual game should use authored parcels grouped into industrial and other zones. The regional authority owns unclaimed parcels. Players may buy land first or place a building and automatically purchase eligible state-owned or listed land.

Land ownership and the building on it should be separate simulation records, even if the user interface combines their purchase. Early land prices can be mostly fixed and based on parcel size, zoning, and infrastructure access. In the early construction model, demolishing a building also sells the land back to the regional authority; a later version may let players retain it.

Land mechanics are not needed in the current headless production prototype. Fixed facility locations are sufficient until the production and logistics model is stable.

## Technical Direction

- Use an engine-independent C++ simulation core where practical.
- Keep economic state independent of Godot scene nodes and rendered objects.
- Use fixed simulation ticks, stable IDs, integer money/quantities, deterministic processing order, and explicit inventory reservations.
- Use Godot for the 3D world, presentation, UI, and content workflows.
- Build and validate Linux native first. Add other platforms only when the solo project has a concrete need and capacity.
- Start single-threaded and profile before adding concurrency.
- Keep deterministic scenario tests runnable from the existing Linux headless build.

### Plainroot Integration

- `~/projects/plainroot-de/plainroot-api` owns the reusable Plainroot libraries.
- `~/projects/plainroot-de/plainroot-game` is the planned home for bridges from Godot to Plainroot libraries. The UI bridge owns drawing and input translation. Other Plainroot components can get their own bridges as needed.
- This game owns its Godot scenes, game UI, and the adapter that exposes its C++ simulation to Godot. If the game uses Plainroot UI, it can consume the bridge from `plainroot-game` as a versioned Godot addon.

### Art Tools and Asset Workflow

- **Blender** for building models and reusable parts. Keep editable `.blend` files and export `.glb` files into the Godot project.
- **Inkscape** for icons, signs, and product symbols. Use simple SVGs in Godot and export PNGs for artwork that uses SVG features Godot renders differently.
- **GIMP** for raster edits, decals, and textures. Keep layered `.xcf` files when needed and export PNGs for Godot.
- **Godot** for assembling the scene, setting up the camera, and building the interface. Keep editable art sources outside the Godot project folder and keep imported assets inside it.

For the first furniture scene, start with simple 3D shapes and a fixed angled camera. Reuse a factory shell for timber, textile, and chair production. Distinguish them with signs and a few props such as log stacks, cotton bales, and pallets. Give the furniture store a distinct storefront. Check that each facility is recognizable at the camera distance used in play before adding detail.

See the [asset creation plan](GAME_DESIGN_DOCUMENT.md#asset-creation-plan-for-the-furniture-scenario) for the modeling order and review checks.

## Current Prototype Status

The repository now has a standalone C++17/CMake headless prototype with cell-budgeted factories, inventory and market-input modules, recipe-driven manufacturing, internal transfer cells, B2B/B2C sales points, and handling-unit storage capacity. The sample scenario exercises Factory A's timber chain, Factory B's textile chain, and Factory C's two-input chair recipe. Processing is deterministic and the runner reports factory stocks, sales, cash, and a state hash.

This is still an early simulation slice. Product quality is tracked from raw-material purchase through inventory, production, internal transfers, and sales stock. Output quality is calculated as 80% quantity-weighted input-material quality and 20% company labor skill contribution (both on a 0–100 contribution scale); labor skill itself is uncapped, starts at 50, and improves by one point per 1,000 completed batches. Idle time grants no experience. Paid training costs $5.00 per skill point. Current timber and cotton market grades are 90 and 85. B2C demand is divided among rich, middle-class, and poor consumers (default shares 20/50/30; configurable per regional demand rule). Their quality premiums are 50%, 20%, and 5% of reference price respectively, so poorer consumers are more price-sensitive. B2B demand remains price-based. Quality does not yet affect recipe choice. Population-derived demographic shares, regional preferences/events, land ownership, and Godot integration remain unimplemented. The goods market abstracts external suppliers.

The recipe catalog includes experimental alternatives for boards and chairs. Bulk-cut boards favor lower processing cost per board at slower throughput; rapid-cut boards favor throughput. Economy and express chairs similarly trade processing cost and production time, with express production consuming more beams. These remain prototype recipe economics; demographic preferences affect B2C outlet selection, while alternate recipes remain available in the catalog rather than wired into additional production lines.

## Recommendations for the Next Simulation Work

The active next milestone is [Demand Calibration and Bottleneck Reporting](NEXT_SIMULATION_MILESTONE.md): define trustworthy product/channel demand metrics, expose constraint evidence, and calibrate demand against production capacity with paired deterministic runs.

Follow-on candidates, in order of demonstrated need:

1. Tune demographic shares and quality-versus-price preferences using controlled product grades and competing firms.
2. Decide how regional demographics should emerge from population, tourism, and events.
3. Decide whether delayed transfers need route- or vehicle-based logistics; retain clear transport-cost reporting.
4. Keep regional demand separate from sale-point behavior so population and event effects do not require redesigning factories.

## Related Documents

- [Game Design Document](GAME_DESIGN_DOCUMENT.md)
- [Simulation Core Draft](SimulationCoreDraft.md)
- [Chair Recipe Experiment](RECIPE_EXPERIMENT.md)
- [Current headless milestone](NEXT_MILESTONE.md)
- [Next simulation milestone](NEXT_SIMULATION_MILESTONE.md)
- [6,000-tick play review](PLAY_REVIEW.md)
