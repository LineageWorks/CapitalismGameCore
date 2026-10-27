# Headless Play Review — 6,000-Tick Pricing Runs

## Setup

Each run used the same default three-factory scenario, started with 50,000
cash, changed only Factory C's chair sale price, and advanced 6,000 ticks. The
chair demand rule uses base demand 1/tick and reference price 120. The current
curve is:

```text
effective demand = base demand * (2 * reference price) / (reference price + offer price)
```

Fractional demand is carried across ticks. The chair recipe outputs one chair
every five ticks, so its standalone theoretical ceiling is 1,200 chairs in
6,000 ticks. The local sales module can handle five handling units per tick;
chairs use five handling units, so sale throughput is at most one chair/tick
and is not the line's steady-state limit.

## Finding: Factory C's configured input targets exceeded its storage

Before the balance adjustment, Factory C targeted 20 beams and 30 textiles.
Those targets represent 120 handling units (20 × 3 + 30 × 2) in a 100-unit
inventory, before reserving any space for chairs. The two targets could not be
satisfied together, and at some prices the full inventory blocked chair batch
outputs.

At a chair price of 900, the 6,000-tick run before adjustment sold 715 chairs;
Factory C ended at 98/100 capacity, and chair production reported
`Output storage full`. This obscured the demand curve: the calculated demand
rate at 900 is about 0.235 chairs/tick, above the chair recipe's 0.2/tick
capacity, but the line still stalled due to storage pressure.

The scenario targets have been reduced to 10 beams and 15 textiles: 60 handling
units combined, leaving room for finished chairs and in-flight reservations.
Repeating the 900-price run sold 1,197 chairs, produced 5,647 total units, and
ended with Factory C at 58 used + 12 reserved out of 100 capacity. The chair
line was active rather than blocked on output storage.

## Interpretation

- At price 120, the line sells about 1,198 chairs over 6,000 ticks, close to
  its 1,200-unit recipe ceiling. The baseline market demand of 1/tick is much
  higher than the line's roughly 0.2/tick capacity.
- Under the inverse-price curve, price 900 implies roughly 0.235 demand/tick;
  price 1,080 implies 0.2/tick. These high values reflect the mismatch between
  the whole-unit base-demand rule and this recipe's production rate, not a
  recommendation that the game should use those prices.
- The storage-target fix removes one artificial deadlock, but a useful next
  balance pass should calibrate configured demand against production capacity
  so ordinary prices produce visible, interpretable tradeoffs.
- Provisional prototype objective: earn at least $1,000,000 net profit above
  starting cash (ending cash >= starting cash + $1,000,000). Provisional loss
  condition: the company attempts an expense it cannot afford.
- These outcome rules are now enforced: an unaffordable purchase, delivery, or
  production charge causes terminal defeat; reaching the net-profit threshold
  causes victory. The runner exposes the result, stops ticks, and allows the
  final state to be inspected or saved.

## Follow-up

Keep the storage-target adjustment and its 6,000-tick regression test. Next,
decide whether regional demand should support fractional base rates, or whether
the prototype scenario should instead increase production capacity. Then
review the next pricing calibration and test these outcomes through longer
agent-play sessions.
