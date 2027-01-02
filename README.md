## Riptide
Riptide is a market simulator that acts as a sandbox to run different types of market research.  Primarily, it handles the environment to test agents on market decisions, simulating a market that reacts to a change in actions.

## Riptide Engine
The engine is a limited market orderbook, prioritizing low latency, speed, and accuracy. It provides a sandbox environment to create agents that can directly interact with the underlying book, and will be (PLANNED) useable as python packages, configged runs, and in native C++. The reason C++ was used was to ensure the ability yo optimize the orderbook speed to be able to simulate both single days and weeks on the market.

## Why Simulated Markets?
A real market, with historical data, allows backtesting of specific strategies. However, since the data are historical, it is impossible to rerun a day, and trying strategies live costs money that may be lost. There are various different uses for simulated markets:
- Testing rule changes: to see how a change in how the market operates can affect trades, realistic trading agents can be run on the exchange to see how their behavior and PnL changes.
- Training RL agents: agents need huge amounts of data, and many tries to see how markets respond to actions. These agents can manage small amounts of money where the market may not react, or larger funds where small movements can impact other users.
- Study large orders: selling or buying large positions can mess with the market, and recorded markets cannot accurately predict possible profitability of a strategy involving large orders that change the market.
- Stress testing strategies: ability to simulate crashes, vanishing liquidity, informed traders, etc.
  However, a simulated market isn't a real market. Strategies that work on simulations may not work in the real market, and the simulation cannot react to real life events. However, a strategy that is understood through a simulation can then be backtested or live tested with more confidence, knowing why make the trades the strategy suggests rather than blindly trusting an opaque model.

## Observability
Riptide offers an observability layer onto trading strategies, both classical and AI-driven ones. A user can investigate the behavior of the agent at each time step, allowing replaying scenarios with modified parameters, changes in actions, or modifications to the environment. This allows fast iteration on trading strategies that are both understandable and profitable.


## Features:
### Done:
- Limit, market, and IOC orders
- Place, cancel, and modify
- Automatic Crossed Book Matching, as well as self-trade prevention
- Private and public message streams for orderbook data
- Queue handling trader requests one at a time
- Trader base class for extending various strategies
- Seeded noise traders
- Summary metrics and Tracking

### Planned( market)
- Simulated time (Jan 2027)
- Informed traders, momentum traders, various market traders (Jan-Feb 2027)
- True Price, and some traders who see it
- Shares, cash, profit tracking for everyone
- Latency, fees, and risk limits
- Config files to set up market, traders, and environment
### Planned (observability)
- Record of every decision + agent inputs
- Branching: Going back to a single decision and changing it, seeing the effet
- Side by side comparisons of strategies
- Explanations of orders filling/not filling
- profit breakdowns
- Changing what agents are able to see to understand why a strategy makes the decisions it does
### Planned (Data)
- Importing CSV and NASDAQ ITCH feed
### Planned (Speed)
- Faster book
- Publish benchmarks
- Parallel processing
### Planned (Python)
- Python package
- Example strats in Python
- Environment for training RL agents
