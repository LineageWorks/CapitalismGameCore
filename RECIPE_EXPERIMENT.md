# Chair Recipe Experiment

> **Historical benchmark:** The source revision for these runs was not
> recorded. The original comparison did not model quality differences between
> chairs; treat its results as evidence for that prototype configuration, not
> as current-build balance values. See the active calibration plan in
> [NEXT_SIMULATION_MILESTONE.md](NEXT_SIMULATION_MILESTONE.md).

## Setup

Each run uses the default three-factory scenario for 10,000 ticks, with the
default $120 chair price and unchanged market demand. Only Factory C's chair
recipe differs. Runs begin with $50,000 and remain in progress after tick
10,000. Each configuration was replayed and produced the same state hash.

| Chair recipe | Chairs sold (B2C) | Beams sold (B2B) | Revenue | Expenses | Ending cash | Net cash change |
|---|---:|---:|---:|---:|---:|---:|
| Economy | 1,427 | 1,894 | $228,060 | $163,825 | $114,235 | +$64,235 |
| Standard | 1,998 | 1,324 | $279,480 | $200,087 | $129,393 | +$79,393 |
| Express | 1,665 | 0 | $199,800 | $196,400 | $53,400 | +$3,400 |

## Findings

- Economy chairs reduce the chair line's processing cost, but the slower recipe
  sells fewer chairs. The unused beams support more wholesale sales, so the
  company's net cash still grows substantially.
- Express chairs outperform Economy on chair sales, but use two beams per chair
  and divert all beam sales from the wholesale channel in this run. The faster
  line does not compensate for the additional input demand and processing cost.
- The Standard recipe is the strongest overall configuration under the current
  market prices, demand, and supply-chain capacities. This is a scenario result,
  not a universal balance conclusion.
- Faster recipe duration alone does not guarantee higher network throughput or
  profit. Shared upstream inputs and the alternative wholesale use of beams
  materially affect the result.

The experiment has no quality grades: every chair sells at the same configured
price. It therefore compares only modeled costs, durations, and input usage.
The test `10,000-tick economy, standard, and express chair recipe comparison`
replays all three configurations and checks these relative outcomes.

## Extended 100,000-tick run

The same configurations were run for ten times longer, again at $120 per chair.
All three completed 100,000 ticks and remained in progress.

| Chair recipe | Chairs sold (B2C) | Beams sold (B2B) | Revenue | Expenses | Ending cash | Net cash change |
|---|---:|---:|---:|---:|---:|---:|
| Economy | 14,284 | 19,037 | $2,285,190 | $1,625,248 | $709,942 | +$659,942 |
| Standard | 19,998 | 13,324 | $2,799,480 | $1,988,087 | $861,393 | +$811,393 |
| Express | 16,665 | 0 | $1,999,800 | $1,951,400 | $98,400 | +$48,400 |

The ranking is unchanged: Standard is most profitable, Economy is second, and
Express is least profitable. Express still cannot meet the $1,000,000 net-profit
victory target at this horizon; none of the three configurations has won or
lost by tick 100,000. The longer run reinforces that the Express bottleneck is
not merely a short warm-up effect: it consumes the beam supply that supports
wholesale revenue while its higher cost absorbs most of its chair revenue.

## Three-firm shared-market run

The runner now has a dedicated competition scenario. Three separate companies
operate Economy, Standard, and Express recipes in the same region. Each firm
has two production lines so their combined capacity can exceed regional demand;
all offer chairs at $120 and share one unit of base demand per tick. Equal-price
seller priority rotates each tick. After 10,000 ticks:

| Firm | Chairs sold | Revenue | Expenses | Ending cash | Net cash change |
|---|---:|---:|---:|---:|---:|
| Economy Works | 2,855 | $342,600 | $206,416 | $186,184 | +$136,184 |
| Standard Furniture | 3,807 | $456,840 | $301,818 | $205,022 | +$155,022 |
| Express Furniture | 3,334 | $400,080 | $395,298 | $54,782 | +$4,782 |

Total sales were 9,996 chairs against 10,000 ticks of base demand. The priority
rotation prevents a fixed module-ID advantage, but actual sales are not split
equally: production capacity, input consumption, and stock availability still
determine which seller can fulfill a rotated opportunity. Standard earned the
most in this run; Express converted higher output into sales but had little
margin after its extra beam and processing costs. This is an initial experiment,
not a fully modeled competitive market or a balance verdict.

### Extended competition run (100,000 requested ticks)

The simulation stopped at tick 64,102 because Standard Furniture reached the
$1,000,000 net-profit victory condition. The terminal outcome freezes all firms
at that point, so the requested 100,000 ticks were not all advanced.

| Firm | Chairs sold | Revenue | Expenses | Ending cash | Net cash change |
|---|---:|---:|---:|---:|---:|
| Economy Works | 18,313 | $2,197,560 | $1,319,392 | $928,168 | +$878,168 |
| Standard Furniture | 24,417 | $2,930,040 | $1,929,978 | $1,050,062 | +$1,000,062 |
| Express Furniture | 21,368 | $2,564,160 | $2,523,310 | $90,850 | +$40,850 |

Standard was the only firm to reach the victory threshold. Economy remained
profitable but below the target, while Express sold many chairs but retained a
small margin because its recipe consumes more beams and incurs higher
processing costs. At termination, 64,098 chairs had sold overall and two
shipments were still in transit.
