# Noise trader

Places and cancels orders at random. It has no opinion on what the price should be and doesn't track its profit.

## Why it exists

It creates activity. A book needs orders arriving, trading and being cancelled before any other strategy has
something to react to. Because its choices are random, its orders carry no information about where the price is
going.

## What it remembers

**Its open orders,** in `idStore`, as each order's number and the quantity left. It needs these to pick an order to
cancel.

| Private message | Change to `idStore` |
| --- | --- |
| `OrderAccepted` | Adds the order |
| `OrderFilled` | Subtracts the fill, and removes the order at 0 |
| `OrderCancelled` | Removes the order |
| `ActionRejected` | Nothing |

It never modifies an order, so it doesn't receive `OrderReduced` or `OrderReplaced`.

**The mid,** in `midPrice`, updated by each `PublicQuote`. If a side is empty, it uses 100 for that side. The mid
is a whole number, so 100 and 105 give 102. It ignores `PublicTrade` and `PublicLevel`.

## What it does when it wakes

It sends exactly one request. 90% of the time that is a new order, and 10% of the time it cancels one of its open
orders, each equally likely. If it has none to cancel, it places an order instead.

A new order is four random choices, made in this order:

| Choice | Rule |
| --- | --- |
| Side | Buy or sell, equally likely |
| Type | 90% limit, 5% market, 5% IOC |
| Price | 5 above or 5 below the mid, equally likely |
| Quantity | 1 to 10, equally likely |

The choices are made one per line instead of inside the call to `placeOrder`, because C++ doesn't fix the order in
which a function's arguments are evaluated. In a different order, the same seed would give a different run.

A market order gets a price as well, and the book ignores it.

## Settings

| Setting | Value | Where |
| --- | --- | --- |
| Chance of a new order | 90% | `OrderOrCancel` |
| Market, limit and IOC weights | 5, 90, 5 | `orderTypeDistribution` |
| Quantity | 1 to 10 | `orderQuantityDistribution` |
| Distance from the mid | 5 | `generateNaivePrice` |
| Price used for an empty side | 100 | `onPublic` |
| Seed | Passed in | The constructor |

It has two random generators, both started from the same seed. `actionRng` only chooses between a new order and a
cancel, and `rng` does everything else. In the old code the simulator made the first choice and the trader made
the rest, each with its own generator. Keeping them separate is what let the rewrite reproduce the old output
exactly. The first choice is made on every wake, even with nothing to cancel, for the same reason.

## What to expect

**It often trades straight away.** The price doesn't depend on the side, so a buy is as likely to be 5 above the mid
as 5 below it. A buy above the mid trades immediately if the best ask is within reach.

**It trades with itself.** It is the only trader for now, so it owns both sides of every fill.

**The price wanders.** Each order is placed around the current mid, and trades and cancels move the mid, so there is
no fixed price it returns to while both sides have orders. When a side is empty, using 100 for it pulls the mid
back towards 100. In a run of 1,000,000 actions with seed 42, trades happened at prices from 47 to 150.
