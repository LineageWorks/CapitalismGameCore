# Headless Operations Loop: Completed Milestone

**Status:** Implemented in the current Linux prototype. The runner, human and
JSONL interfaces, operational actions, named saves, three-firm competition
scenario, and deterministic scripted-agent replay are present. Godot is the
selected future presentation engine, while current work remains focused on the
headless simulation. Linux native is the first platform target for this solo
project. The original plan below is retained as a record of the scope and
acceptance criteria; its implementation steps are no longer the active roadmap.

The next simulation milestone is [Demand Calibration and Bottleneck Reporting](NEXT_SIMULATION_MILESTONE.md).

## Purpose

Turn the existing simulation runner into a small CLI game that is pleasant for
people to use and reliable for AI agents to play and test. A player or agent
should be able to inspect the production network, advance time, understand
bottlenecks, and make meaningful operating decisions without graphics or
manual C++ edits.

This milestone grows the simulation through play and testing. It does not add a
GUI, Godot integration, land ownership, extraction industries, consumer
simulation, or multiplayer. If a later test genuinely needs interactive GUI
input, inspect the UI and application toolkit in `~/projects/LatticeDesktop/`
before choosing or building one.

## Original implementation plan (historical)

The following sections record the original plan and acceptance criteria. They
are retained for context; completed items are not current tasks. For current
work, use [NEXT_SIMULATION_MILESTONE.md](NEXT_SIMULATION_MILESTONE.md).

### Implementation layout

- Keep `src/simulation.cpp`, `src/simulation_tick.cpp`, and
  `include/capitalism/simulation.hpp` as the rules/state layer; do not put CLI
  formatting or command parsing there.
- Replace the demo-only loop in `src/main.cpp` with the runner entry point.
- Add `include/capitalism/runner.hpp` and `src/runner.cpp` for command types,
  parsing, dispatch, and read-only observation building. Keep JSON and terminal
  rendering in separate small files (`src/runner_json.cpp` and
  `src/runner_text.cpp`) if they are more than trivial.
- Add `tests/runner_tests.cpp` as a distinct executable and CTest target; retain
  `tests/simulation_tests.cpp` for simulation rules.
- Update `CMakeLists.txt` and `README.md` when targets and user commands exist.

### Public interaction contract

Use one process with newline-delimited commands on standard input. The runner
starts the default three-factory scenario. Commands are a small documented
vocabulary rather than arbitrary shell or a second simulation API:

```text
/help
status
factories
recipes
build 1 3
factory 3
inventory 12
shipments
tick 10
module 7 enable
price 9 Chairs 125
recipe 8 3
train 1 5
/quit
```

`recipes` exposes recipe inputs, outputs, cycle duration, and processing cost.
`build <company-id> <chair-recipe-id>` is the current constrained expansion
action: it costs $25,000, requires a $10,000 remaining-cash reserve, and creates
a two-line chair factory using beams/textiles from the input market plus a
separate furniture store. A company transfer supplies chairs to that store,
which serves B2C demand; the build response returns both facility IDs. General
factory layouts, arbitrary supply-chain wiring, and land/building purchase
economics remain future work.

Runner-control commands use a `/` prefix (`/help`, `/save`, `/load`, `/quit`);
game inspection and action commands remain unprefixed. Future runner controls,
such as `/options`, follow the same convention.

Human mode prints readable text. `--jsonl` prints exactly one JSON object per
input line and no banners/progress text to stdout; diagnostics go to stderr.
JSON is output-only in this milestone, so input parsing remains a small,
strict command parser instead of introducing a JSON dependency. Identifiers are
decimal integers, enum-like values are case-insensitive documented names, and
extra/missing arguments are rejected.

Every JSONL response has `schema_version: 1`, `ok`, `command`, `tick`,
`state_hash`, and either `data` or an `error` object. Query responses use the
same field names/order and deterministic array ordering on every run. Action
responses include a fresh observation of the affected entity. Use a tested JSON
string-escaping helper; never concatenate unescaped user-provided names/details
into JSON. Do not include timestamps, memory addresses, or other nondeterministic
fields.

Supported actions include `tick`, module enable/disable, sale-price change,
manufacturing recipe selection, paid labor training, and constrained chair
factory construction. Actions use existing `Simulation` methods; invalid
IDs/types/values return a failed result without partial mutation. General
factory/module placement and wiring remain future work.

### Step 1 — Define the CLI interaction contract

- Keep `SimulationCore` independent of terminal/UI code.
- Put input parsing and presentation in `SimulationRunner` (or a separate CLI
  target if the runner becomes crowded).
- Use explicit commands with predictable output; invalid commands must explain
  the expected syntax and leave simulation state unchanged.
- Treat commands as game actions and queries, not as an unrestricted shell.
  Every action must have a clear result and validation response.
- Provide a stable machine-readable JSON Lines mode for observations and action
  results, while retaining a readable human mode.
- Keep machine-readable output versioned and free of incidental prose so agent
  clients and tests can consume it safely.
- Implemented contract choice: commands remain strict plain-text lines in both
  modes; `--jsonl` changes responses only. A `tick` command is capped at
  1,000,000 ticks to prevent one request from monopolizing the process.
- Keep deterministic ticks: simulation advances only when the player requests
  it (or explicitly selects a run count).

### Step 2 — Add useful inspection and time controls

- Add `/help`, `status`, `factories`, `factory <id>`, `inventory <module-id>`,
  `shipments`, and `tick [count]` commands.
- Show company cash/revenue/expenses, produced/purchased/transferred/sold
  totals, unmet demand, and transport costs in `status`.
- For factories, show cell use, modules, stock, active batch completion tick,
  and each module's block reason/detail.
- Make output stable and readable for humans; retain deterministic ordering so
  command transcripts can be compared in tests.
- Include active batch `finish_tick`, shipment dispatch/arrival ticks, and
  on-hand versus reserved inventory capacity; these explain why a line is
  running or blocked without exposing private engine state.

### Step 3 — Add safe, useful operating decisions

- Add commands to enable/disable a module, change a sale price, and select a
  manufacturing recipe where the core API permits it.
- Report rejected changes clearly (unknown ID, wrong module type, invalid
  price/recipe, or active batch) and verify they do not partially mutate state.
- Do not expose every internal field as a command; support only decisions the
  simulation currently models correctly.

### Step 4 — Add scenario and command-level tests

- Test command parsing, valid and invalid input, stable output, and that
  inspection commands do not mutate state.
- Test an end-to-end transcript that advances the existing three-factory
  scenario, inspects a bottleneck, changes an allowed setting, and observes the
  resulting state.
- Add a repeatable agent-play harness: feed observations to a simple scripted
  policy, apply its actions through the same public CLI/action interface, and
  record score/outcome, action trace, and state hash.
- Support deterministic scenario seeds/setup so the same agent decisions can
  be replayed and compared exactly.
- Test malformed agent input, invalid actions, output-schema stability, and
  that failed actions leave the simulation unchanged.
- Pin representative JSONL responses (including quotes, backslashes, and
  control-character escaping), but avoid snapshots of the entire growing
  scenario where focused field assertions are clearer.
- Add explicit tests for each new simulation behavior before or alongside its
  implementation; keep deterministic state-hash checks where applicable.
- Keep unit tests for the core separate from runner/CLI tests.

### Step 5 — Review simulation behavior exposed by play

- Use CLI sessions to identify confusing status reasons, operational dead ends,
  or choices that have no visible consequence.
- Fix correctness issues in the core rather than hiding them in CLI logic.
- Record discovered economic/design questions as open decisions, not accidental
  rules embedded in code.

## Acceptance criteria

- A user can launch the runner, get help, inspect the default scenario, advance
  a chosen number of ticks, and inspect what changed.
- A user can make at least one supported operational change from the CLI and
  observe its effect in later ticks.
- A basic scripted agent can inspect, choose an action, and advance the game
  through a documented, versioned interface without parsing human-formatted
  output.
- Replaying the same scenario and agent action trace produces the same outcome
  and state hash.
- Invalid commands and invalid state changes are clear and non-mutating.
- CLI code does not own or duplicate simulation rules.
- The full core and CLI test suites pass on Linux; the same sources and tests
  remain buildable on Windows.
- No graphics, GUI toolkit, or engine dependency is introduced.

## Suggested implementation order

1. **Runner seam:** add the runner library/types and wire `simulation_runner`
   without changing core behavior; verify existing test suite unchanged.
2. **Parser first:** implement strict command parsing and `/help`; test every
   command's valid shape, wrong arity, invalid number, unknown command, and
   extra tokens before adding state mutation.
3. **Read-only play:** add status/factory/inventory/shipment queries in both
   output modes; verify queries preserve `state_hash()`.
4. **Tick and actions:** implement `tick`, enable/disable, price, and recipe
   commands by delegating to existing APIs; verify accepted actions change the
   expected state and rejected actions preserve the complete hash.
5. **Agent harness:** write a small deterministic policy in the runner tests
   (not an LLM integration) that uses observations/actions to play a bounded
   scenario; replay its action trace twice and compare hashes and outcomes.
6. **Usability and local validation:** document invocations; run the CMake
   build and CTest on Linux. Cross-platform verification is deferred for now.
7. **Play review and design decisions:** use human and scripted-agent sessions
   to log actual bottlenecks, confusing decisions, and operational dead ends.
   Explicitly decide what success means and whether/when a company can lose
   before adding bankruptcy or other failure mechanics. Then select the next
   simulation mechanic to grow.

The first 6,000-tick pricing review is recorded in [PLAY_REVIEW.md](PLAY_REVIEW.md).
It found and fixed Factory C input targets that exceeded its shared inventory
capacity. The remaining balance question is how to align base regional demand
with recipe throughput at ordinary prices. Provisional outcome rules are to
win by earning at least $1,000,000 net profit over starting cash and lose when
the company attempts an expense it cannot afford. Both terminal outcomes are
now enforced, exposed through CLI status, and preserved in versioned saves.

## Agent-play principles

- Agents receive the same public observations available to the player; do not
  leak hidden engine state through a special testing interface.
- Keep the action set small, explicit, validated, and documented.
- Make each response identify success/failure and return the relevant updated
  observation, without requiring an extra guesswork-heavy parsing step.
- Build agent capability from the simulation's meaningful decisions, not from
  arbitrary command complexity. Agents should help expose exploitable or
  confusing rules, not drive design toward automation for its own sake.

## Delivered follow-up (historical notes)

- Added stream-based save/load, including cost valuation, reservations, batches
  in progress, and shipments in transit. The format has since advanced to
  version 5; version 1–4 compatibility is documented in [README.md](README.md).
- Added terminal victory/defeat handling and outcome persistence. The current
  loader supports save versions 1–5; see [README.md](README.md) for current
  format details.
- Added save corruption/version rejection tests and deterministic continuation
  checks after restore.
- Added a 10,000-tick save/resume soak test with inventory capacity/value
  invariants.
- Added CLI named save slots using `/save <slot>` and `/load <slot>`, with
  safe replacement, slot validation, and help/round-trip coverage.
- Added a three-company shared-market recipe competition scenario, selectable
  with `simulation_runner --scenario recipe-competition`. Equal-price sale
  priority rotates by tick, and tests verify no permanent module-ID advantage,
  shared demand, firm ownership, and deterministic 10,000-tick replay.
- Upgraded the scripted-agent runner test into an observation/action loop: it
  discovers the furniture factory and sales modules through CLI observations,
  reacts to chair stock and sales by changing price, and records/replays its
  action trace, final score, outcome, and state hash.
- Replaced per-tick integer price-demand truncation with deterministic
  fixed-point fractional demand carried across ticks and a continuous inverse-
  price curve on both sides of the reference price. Fractional carry is part of
  the current version-5 save format.

Windows-side verification is deferred. The simulation core remains independent
of filesystem paths while the CLI owns slot storage policy.
