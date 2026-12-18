# Market making simulator

An event-driven C++20 simulator for comparing two-sided quoting policies. Both policies see the same incoming orders, and a FIFO matching engine determines which quotes actually fill.

**What happens when quotes arrive late?** In the volatile simulation, shifting quotes with inventory lowered mean absolute position from 5.25 to 2.49 units with immediate updates. A three-event delay reversed the effect. Exposure rose from 5.71 to 7.41 units.

![Inventory exposure for fixed and adjusted quotes by market and delay](market-making-simulator/docs/exposure.svg)

The [sample results](market-making-simulator/examples/summary.csv) use synthetic order flow. Each point averages 20 paired paths of 1,000 events.

## Run the experiment

Use Make, a C++20 compiler and Python 3.9 or newer on macOS or Linux. The matching engine is included, and the reporting tools use only the Python standard library.

From the repository root, enter the simulator folder and run the tests and demo.

```sh
cd market-making-simulator
make test
make demo
```x

Open `results/report.html` in a browser. On macOS, run `open results/report.html`. A [saved report](market-making-simulator/examples/report.html) is also included for offline viewing. The default run produces 240 simulations across three market regimes, two delays, two policies and 20 seeds.

To compare a smaller inventory limit and a longer delay, run the following command. Each demo replaces the generated files in `results/`.

```sh
make demo ARGS="--limit 6 --lag 5 --fee 10 --steps 2000 --seeds 30"
```

| Option | Default | Meaning |
| --- | ---: | --- |
| `--steps` | 1,000 | Events per path, from 10 to 9,000 |
| `--seeds` | 20 | Paired seeds per regime, from 1 to 500, starting at seed 100 |
| `--limit` | 12 | Absolute position limit in units, from 1 to 1,000 |
| `--lag` | 3 | Delayed quote age in events, from 1 to one less than the path length. Each run also includes zero delay. |
| `--fee` | 2 | Hundredths of a tick per unit filled, from 0 to 100,000. The default costs 0.02 ticks per unit. |

## How a fill happens

The [strategy](market-making-simulator/src/strategy.hpp) quotes one unit on each side of a reference price. The fixed policy quotes two ticks away. The inventory policy lowers both prices by one tick when long at least four units and raises both when short at least four.

For example, at a reference of 100 with an inventory of +4, the fixed policy bids 98 and asks 102. The adjusted policy bids 97 and asks 101. Its lower ask can help reduce the long position, at the cost of a lower sale price.

The [event loop](market-making-simulator/src/simulate.cpp) processes each step in this order.

1. Move the reference price and record the quote decision using current inventory.
2. Deliver the decision scheduled for this event. Apply the position cap and suppress quotes that would cross fresh background liquidity.
3. Cancel changed quotes. Add two units of background liquidity per side at the reference price plus or minus two ticks. A new quote at the same price joins behind them. An unchanged resting quote retains its place.
4. Submit the incoming market order to the [matching engine](market-making-simulator/include/book.hpp). Update the strategy account only for fills against its own order IDs.
5. Remove residual background liquidity, mark the position and update drawdown.

## Compare the policies

| Synthetic market | Delay in events | Fixed drawdown | Adjusted drawdown | Fixed fill rate | Adjusted fill rate |
| --- | ---: | ---: | ---: | ---: | ---: |
| Balanced | 0 | 41.37 | 13.53 | 71.3% | 72.5% |
| Falling | 0 | 358.87 | 109.21 | 52.8% | 66.6% |
| Volatile | 0 | 366.24 | 120.31 | 59.6% | 64.1% |
| Volatile | 3 | 358.83 | 428.47 | 55.0% | 49.7% |

Drawdown is the mean of each path's largest peak-to-trough loss in marked equity, measured in ticks. Fill rate measures the fraction of events with an active strategy quote that produced a strategy fill. The five-event markout measures the signed change from the fill price to the future reference price, before fees. It is computed after execution and never enters the quote decision.

## Output files

| Path | Contents |
| --- | --- |
| `results/report.html` | Summary table and six inventory and equity charts |
| `results/summary.csv` | Aggregates by market, lag and policy |
| `results/runs.csv` | Individual runs. Pair on regime, seed and lag before comparing policies. |
| `results/path.csv`, `results/fills.csv` | Detailed event and execution logs for seed 100. Monetary columns ending in `_ct` use hundredths of a tick. |
| `results/quotes.csv` | Best prices and sizes before the incoming order, for the balanced, inventory-adjusted, zero-delay path at seed 100. See [sample quotes](market-making-simulator/examples/quotes.csv). |

## Verification and limits

[C++ unit tests](market-making-simulator/tests/unit.cpp) cover quote placement, position limits, crossing checks and fees. The [Python reconciliation test](market-making-simulator/tests/reconcile.py) reconstructs 24 detailed paths from the fill logs, checks that both policies received identical market events, and compares cash, positions, drawdown and markouts with the simulator.

The reference price is observable, customer orders do not respond to the strategy, and background depth refreshes each event. Cancellation happens immediately when a changed quote arrives. Final inventory is marked at the reference price without a liquidation charge. These assumptions limit how far the simulated results generalize.
