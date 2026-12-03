# Plainroot integration — implementation handoff

Date: 2026-12-03
Status: design review and implementation recommendations; no implementation or balance changes made.
Owner boundary: implementation agent handles engineering; PlainrootArt workspace focuses on assets, game visuals and visual specifications.

## Reviewed sources

- [CapitalismGameCore](https://github.com/LineageWorks/CapitalismGameCore): main tree 58fd5e3a43eadbc08a46cfef2b0e32720fedf01c; README, game summary, next simulation milestone, play review, CMake, simulation header, inventory/tick/persistence and test inventory.
- [plainroot-api](https://github.com/LineageWorks/plainroot-api): aggregate workspace and component pins.
- [plainroot-ui](https://github.com/LineageWorks/plainroot-ui): README and design-system roadmap.
- [plainroot-games](https://github.com/LineageWorks/plainroot-games): README, .gitmodules, docs/godot-integration.md and historical UI roadmap.
- [plainroot-godot](https://github.com/LineageWorks/plainroot-godot): README and src/theme.cpp.
- [Snake](https://github.com/LineageWorks/plainroot-snake): godot/snake.gd and godot/menu_theme.gd.
- [Blocks](https://github.com/LineageWorks/plainroot-blocks) and [Breaker](https://github.com/LineageWorks/plainroot-breaker): godot/game_theme.gd.
- [plainroot-graph](https://github.com/LineageWorks/plainroot-graph): README, graph.h and graph.hpp.
- [plainroot-graph-lua](https://github.com/LineageWorks/plainroot-graph-lua): README and declarative source contract.

These were static reads of repository main branches, not a build or runtime validation. Resolve the actual pinned revisions before implementing.

## Architecture and ownership

Keep CapitalismGameCore headless, deterministic, C++17 and independent of Godot and Plainroot presentation dependencies. Preserve the existing CLI and JSONL interface, save compatibility, and deterministic tests. Godot owns world rendering, camera, input, UI composition and animation. A game-specific GDExtension exposes validated commands and read-only simulation snapshots. Do not make scene nodes authoritative economic state.

Use plainroot-godot as the shared integration layer, plainroot-ui as the authoritative design-system reference, and plainroot-api as the workspace for reusable libraries. The current Games documentation supersedes the historical custom engine/UI roadmap. Production menus in Snake, Blocks and Breaker use Godot Controls styled with Plainroot tokens; the direct native plainroot-ui pause panel is experimental, not a complete production widget bridge. Do not introduce a second event loop or a separate UI framework.

Reuse PlainrootTheme.follow_system_theme(), dispatch_system_theme(), get_system_tokens(fallback_dark), and get_tokens(dark). The current bridge exports primary, on_primary, surface, surface_container, surface_container_high, on_surface, outline, outline_variant, error, space_3, space_6 and dark. Extend shared tokens only where justified; do not assume the full UI theme ABI is already exposed. Reuse PlainrootGamePreferences for game-owned settings, not simulation saves. Follow the existing Godot workspace toolchain/export conventions, verifying pins and Linux/Wayland behavior.

Snake uses a Theme subclass, theme polling, portal dark-mode fallback, and runtime theme updates. Blocks and Breaker have identical game_theme.gd implementations at the reviewed revisions: consider extracting shared theme helpers into plainroot-godot instead of copying another implementation. Preserve focus indicators, mirrored styles, localized labels, RTL, responsive layout and accessible controls. Existing game locale set is en/de/ru/ar/he plus system default; Capitalism translation coverage must be verified separately.

## Charts

plainroot-graph is renderer-neutral chart geometry, with a versioned C ABI and C++ wrapper. It provides linear/log10 scales, fitting, ticks, axes, grids, line/area/scatter/bar layouts, pie/donut sectors, pan/zoom, and hit testing with stable layer/datum IDs. It does not draw widgets, labels or colors, and does not retain application data. The host owns output buffers and rendering. Limits include 64 layers, 65,536 samples per layer, 131,072 total samples, 262,144 geometry records, 256 ticks per axis and 4,096 polar slices.

Propose a reusable PlainrootGraphControl in plainroot-godot (name and API provisional). Use the graph C ABI or isolate the C++20 std::span wrapper in the adapter; do not raise the simulation core language baseline merely for charts. Link through the installed plainroot-graph pkg-config package and existing workspace dependency conventions. The adapter should translate geometry to Godot canvas drawing, manage clipping, labels, legends, theme roles, pointer hit tests, tooltips, keyboard access, zoom/pan, and resize. Keep bounded immutable data snapshots and cache geometry until data/domain/viewport changes. Avoid copying unbounded history each frame. Keep integer economic values authoritative; convert to double only for chart presentation, with precision considerations for very large values.

First charts: cash/revenue/expenses over time (distinguish cash growth from accounting profit), product/channel potential demand versus sales and unmet demand, factory output and throughput, inventory used/reserved/free, transport costs, quality, and competitor comparisons. Demographic composition can use pie/donut; label configured population shares separately from realized sales shares. Do not invent unavailable metrics or treat historical prototype results as current measurements.

plainroot-graph-lua is optional later: trusted declarative chart specs, host-registered data sources and opaque actions. It is not a sandbox for hostile scripts and requires C++23 to build. Do not introduce it for the first chart prototype unless there is a concrete need.

The production-network editor is a distinct node/edge problem, not a Cartesian chart. Use a Godot graph/port interaction layer or evaluate GraphEdit/GraphNode; the core remains authoritative for connections and validation. Do not force node layout into plainroot-graph.

## Simulation review and dependencies

Follow NEXT_SIMULATION_MILESTONE.md for market accounting and bottleneck diagnostics. Historical PLAY_REVIEW.md documents a supply-limited chair line (0.2 chairs/tick versus base demand 1/tick at reference price 120); the old curve implies demand equals capacity near price 1080 before quality adjustments. This is historical evidence, not a current balance verdict. Use paired deterministic experiments and product/channel metrics before changing balance. Preserve current victory/loss rules during that milestone.

Potential technical issue: complete_production() in src/simulation_tick.cpp ignores release_capacity() and add_stock() results before incrementing production statistics. Inventory insertion can fail on value/quality arithmetic even when capacity is reserved. Investigate transactional completion and test failure paths. Audit cumulative arithmetic and shipment arrival similarly; no runtime failure was reproduced in this review. Consider clang-format and Linux CI with ASan/UBSan. Existing CMake test suites include deterministic soak and save/load coverage; their passing status was not verified. Data-driven products may be useful later, not a prerequisite for the vertical slice.

## Implementation sequence and acceptance

1. Reconcile current design docs with actual plainroot-godot ownership (older Capitalism docs refer to a planned plainroot-game bridge). Confirm workspace placement and dependency pins with maintainer.
2. Complete or coordinate the existing demand/accounting milestone; expose truthful public metrics and bounded time-series sampling. Decide history persistence explicitly.
3. Build a minimal game-specific Godot adapter for existing scenarios, without changing simulation behavior. Verify identical command traces produce identical hashes through CLI and adapter.
4. Prototype the shared chart control with line/bar charts, theme switching, resizing, hit testing and accessible textual summaries; add tests for empty/gapped data, invalid domains and resource bounds. Submit shared-library changes to their owning repository and update pins only after review.
5. Compose the furniture vertical slice: region HUD, factory inspector, inventory/market panels, time controls and price/recipe commands. Add network editing only as core capabilities permit. Test Linux native, Wayland, keyboard focus, RTL and theme switching; run existing CTest and Godot smoke tests.

## Art and visual handoff

PlainrootArt will own proposed visual direction and asset specifications: timber/textile/furniture factories and store, reusable industrial shells, production modules, goods, roads/loading yards, vehicles, icons, camera and material conventions. Preserve editable Blender sources under art/ and runtime GLB exports under godot/assets/. Existing timber pilot is 14 x 10 m with ground-centered origin and front +Z in glTF. Existing blockout and preview are starting references, not final approvals.

UI visual specifications should use Plainroot semantic roles and existing game component patterns, not hardcoded independent light/dark palettes. World materials and game-specific product/status iconography can have their own consistent visual language. Proposed stylized realism, orthographic/angled camera and industrial material palette require art review. The first visual milestone should be the furniture scenario, not broad content expansion.

## Non-goals and review status

No new framework, engine replacement, multiplayer, stock market, extraction industry expansion or balance change is authorized by this document. No code was compiled, tests executed, Blender models rendered, or new simulation runs performed during the review. Recommendations are not implementation approvals beyond the user's direction to reuse Plainroot libraries and separate engineering from art work.
