# Game Run Reviewer Instructions

Use this guide when reviewing an agent-controlled Capitalism simulation run.
Save each completed review as a Markdown file in this project's
`game-reviews/` directory. That directory is the team's canonical local review
archive and is intentionally Git-ignored; it is independent of
plainroot-agent-memory.

Name new files `YYYY-MM-DD-<scenario>-<run-id>.md`, using lowercase
kebab-case for the scenario and a short unique run identifier. Existing review
filenames are retained as legacy records. Start from the format in
[`game-reviews/README.md`](game-reviews/README.md). Keep reviews concise,
evidence-based, and useful for comparing runs. Do not save full transcripts,
credentials, or entire JSONL logs.

Use plainroot-agent-memory only for separate agent context such as a concise handoff or a note pointing to a review file. Do not treat memory records as the review archive, and do not maintain competing copies of the same review there. The review file should remain complete and understandable without the memory service.

## Review record format

Use these headings in each record. Write `unknown` when data is unavailable; do not invent it.

```text
Review ID:
Scenario and version:
Run length / stop reason:
Initial state hash:
Final state hash:
Agent and policy:
Firms controlled:

Outcome:
Key metrics:
Notable decisions:
Operational constraints:
Evidence:
Interpretation:
Possible lessons:
Open questions:
Confidence:
Related reviews:
```

### Required content

- **Outcome:** State whether the run completed, ended early, or reached a win/loss condition. Include the tick and reason.
- **Key metrics:** Report per firm where possible: net profit, revenue, expenses, cost of goods sold, units sold, unmet demand, labor skill, factory count, and meaningful inventory or capacity bottlenecks. Include market totals when they help explain competition.
- **Notable decisions:** Record consequential actions with tick, action, and observed reason or agent-stated rationale. Include factory construction, recipe changes, prices, training, and disabling production.
- **Operational constraints:** Note observed shortages, full storage, idle or blocked lines, cash constraints, delivery delays, or unused capacity. Distinguish observed constraints from suspected causes.
- **Evidence:** Cite state hashes, status observations, command results, or saved run artifacts. Include enough detail for a later reviewer to verify important claims.
- **Interpretation:** Explain what the evidence may mean. Label causal explanations as hypotheses unless a controlled comparison supports them.
- **Possible lessons:** List candidate strategy lessons separately from confirmed game rules and approved design decisions.
- **Confidence:** Use `low`, `medium`, or `high`, with one sentence explaining the rating.
- **Related reviews:** Reference comparable scenario, recipe, pricing, or agent runs when known.

## Comparison and conclusions

1. Compare like with like. Record scenario, starting state hash, run length, market setup, and policy differences before attributing outcome differences to an agent decision.
2. Separate observations from explanations. For example, “inventory reached capacity and production blocked” is an observation; “the expansion was unprofitable because storage was too small” is a hypothesis unless tested.
3. Account for the whole firm. High sales or skill alone do not establish success; consider margins, fixed and variable costs, cash, inventory, throughput, unmet demand, and terminal outcome.
4. For competitive runs, report each firm and the shared market. Note that competitors’ actions can change results even when a firm’s policy stays the same.
5. Treat a single run as a lead for further testing, not a balance verdict or design decision. Recommend repeated or controlled runs when the evidence is ambiguous.
6. Preserve negative and mixed results. Do not omit a review because an agent performed poorly or because its strategy did not support the expected conclusion.

## Review hygiene

- Attribute actions and conclusions to the correct agent or firm.
- Keep measured facts, agent explanations, reviewer hypotheses, and proposed game-design changes clearly distinct.
- Include the simulation build or source revision if available; avoid assuming results from different revisions are directly comparable.
- Use stable terms and include searchable keywords such as recipe names, product, price, expansion, training, storage, and scenario.
- Do not turn a candidate lesson into a durable game rule. Record design recommendations as proposals requiring later review across multiple runs.
- Treat any agent-memory handoff as fallible context. Check the referenced review file, simulation revision, scenario, and assumptions before applying it to a new run.
