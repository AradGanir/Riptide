# Code overview

What each part of the code is responsible for, and how one order travels through all of them.

Describes the code as of 2026-12-29.
Board: [[todo]]

## The parts

| Part | Job | Folder |
| --- | --- | --- |
| [[Orderbook]] | Matches orders and records what happened | `engine/` |
| [[Exchange]] | Stands between the traders and the book. Knows who owns each order, and turns the book's events into messages | `engine/` |
| [[Trader]] | Base class for everyone who trades. Reads messages, then acts | `engine/` |
| [[Tracker]] | Counts orders and trades, and samples the book | `engine/` |
| [[Simulator]] | Owns the exchange and the trader, and runs the loop | `simulation/` |
| [[All traders\|Traders]] | The strategies, each a subclass of `Trader` | `simulation/traders/` |

`apps/simulate.cpp` is the program: it runs the simulator and prints the results.

CMake builds `engine/` and `simulation/` as two libraries. `simulation` links to `engine` and never the other
way around, so the engine can be used without the simulator.

```mermaid
flowchart LR
    Simulator -->|wake| Trader
    Trader -->|place, cancel, modify| Exchange
    Exchange -->|add, cancel, modify| Orderbook
    Orderbook -->|events| Exchange
    Exchange -->|messages| Trader
    Exchange -->|events| Tracker
```

## Why the exchange is in the middle

A trader holds a reference to the exchange and never to the book. Everything it knows arrives as a message, so
it can't see who owns an order or read a price it hasn't been sent.

The book has no idea that traders exist, so matching can be tested and changed without them. The fuzz test
runs the book alone for this reason. Ownership, order numbers and routing are the exchange's problem.

## How one order travels

The [[Noise trader]] has one order in the book, its order 4, selling 6 @ 105. The simulator wakes it, and it
decides to buy 10 @ 105.

1. **`Simulator::runBook`** calls `trader.wake()`.
2. **`Trader::wake`** reads every message in the inbox, which brings the trader's records up to date, and then
   calls `act()`.
3. **`NoiseTrader::act`** picks a side, type, price and quantity, and calls the `placeOrder` it inherited.
4. **`Trader::placeOrder`** gives the order the trader's next number, 9, and passes it to the exchange along
   with the trader's own number.
5. **`Exchange::placeOrder`** gives the order its `OrderId` and records that it is this trader's order 9.
6. **`OrderBook::addOrder`** checks the order, trades 6 @ 105 and rests the other 4. It adds each step to its
   list of events and returns no error.
7. **`Exchange::publishEvents`** takes the events. It gives each one to the tracker, then puts the matching
   messages into inboxes. The quote goes last.
8. Everything returns, and the messages wait in the inbox until the simulator wakes the trader again.

| Book event, also given to the tracker | Messages to the trader |
| --- | --- |
| accepted: buy limit 10 @ 105 | order 9 accepted, buy limit 10 @ 105 |
| filled: 6 @ 105, aggressor buy | order 9 bought 6 @ 105, taker<br>order 4 sold 6 @ 105, maker<br>trade: 6 @ 105, aggressor buy |
| book update: sell 105, total 0 | level: sell 105, total 0 |
| book update: buy 105, total 4 | level: buy 105, total 4 |
| | quote: bid 105, ask 0 (none) |

The trader gets both `OrderFilled` messages because it owns both orders. With one trader in the simulation,
every trade is a trade with itself.

A cancel or modify takes the same path. The difference is in step 5, where the exchange looks up the `OrderId`
from the trader's number instead of making a new one.

## Two rules about timing

**The book finishes before anyone hears about it.** Nothing is called during matching. The exchange collects the
events once `addOrder` has returned, so no trader can act while an order is half matched.

**A trader reads everything before it acts.** One order can cause many messages. If a trader reacted to each one,
it would act on prices that a later message in the same inbox already replaced.

Steps 4 to 7 are ordinary function calls inside `act()`, so an order has been matched and published by the time
`placeOrder` returns. The planned request queue changes that, and is described in
[[Event protocol#Not built yet]].
