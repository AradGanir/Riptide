# Tracker

Collects the numbers printed at the end of a run. It listens to the book's events and looks at the book itself
every so often.

Describes the code as of 2026-12-29.
Code: `engine/include/riptide/tracker.h`, `engine/src/tracker.cpp`

It belongs to the [[Exchange]], which passes it every event before sending the messages for that event. It only
watches: nothing it does affects the book or the traders. It doesn't know who owns an order, so all its results
are for the whole market.

## Counting events

### `void onEvent(const Event& event)`

| Event | What it does |
| --- | --- |
| `EventAccepted` | Counts the order and starts following it |
| `EventFilled` | Counts the fill, adds up quantity and cost, and updates the lowest, highest and last price. Lowers what is left of both orders, and counts any that reach 0 as completely filled |
| `EventReduced` | Lowers what is left of the order |
| `EventCancelled` | Counts the cancel by its reason and stops following the order |
| `EventBookUpdate` | Nothing |

### Why it follows orders

The events don't say everything the tracker reports. No event says that an order is completely filled, and a
cancel doesn't say whether the order ever traded. So the tracker keeps a `LiveOrder` for each open order, with its
original and remaining quantity. When the two are equal, the order has never traded.

A reduction would break that comparison, because it lowers what is left without a trade. `onEvent` therefore
takes the same amount off the original quantity.

### Modified orders

The book writes a cancel and an accept when a modify moves an order. The tracker counts the cancel under
"Modified" and not as the end of an order, and it counts the accept like any other. A moved order therefore adds
one to "Accepted" each time it moves, and is followed as if it were new. Shrinking an order in place counts as
neither.

Every accept ends up in exactly one place, which makes a useful check:

```
Accepted = Completely filled + Partly filled, cancelled + Cancelled, never traded + Modified + Still live
```

## Sampling the book

### `void sample(const OrderBook& book, std::uint64_t step)`

Stores one `Sample`: the step, the spread, the mid, the quantity at each best price, and the quantity and number
of orders on each side. The [[Simulator]] asks for one every 100 steps.

If either side is empty there is no spread or mid, so the sample repeats the last ones. The mid starts at 100
until there is a real one. The mid is a `double`, so it keeps half ticks: 100 and 101 give 100.5.

## Printing

### `void printMetrics()`

Prints four sections: orders, cancels, trading and the book.

- The average price is weighted by quantity: the total cost divided by the total quantity traded.
- The prices are left out if nothing traded.
- The average spread skips samples with an empty side, because their spread is only a repeat. It prints how many
  were skipped.

The mid and the quantities in each sample are stored but not printed.
