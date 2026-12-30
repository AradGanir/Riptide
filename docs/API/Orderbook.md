# Orderbook

A single-instrument limit order book. It matches incoming orders by price, then by arrival time, and
stores whatever is left of limit orders.

Describes the code as of 2026-12-29.
Code: `engine/include/riptide/orderbook.h`, `engine/src/orderbook.cpp`, and `level.h` and `level.cpp` beside them

The book only does matching. It doesn't know that traders exist or who owns an order, and it records what
happened as [[#Events]]. The [[Exchange]] is its only user in a simulation, and turns those events into the
messages in [[Event protocol]].

## Example
```CPP
OrderBook book;
Order ask{1, Side::Sell, OrderType::Limit, 100, 10};
Order bid{2, Side::Buy,  OrderType::Limit, 105, 15};

book.addOrder(ask);                 // rests, no trades
book.addOrder(bid);                 // trades 10 @ 100
// bid.remainingQuantity == 5, and those 5 now rest at 105

Events events = book.takeEvents();  // both accepts, the fill, and the level changes
```

- Best price trades first. At equal prices, the oldest order trades first.
- Trades happen at the **resting** order's price, not the incoming one's.
- A partially filled resting order keeps its place in the queue.
- Market and IOC orders never rest. What they can't fill is cancelled.
- A rejected action changes nothing in the book.

## What you pass in and get back

### `Order`

| Field | Meaning |
| --- | --- |
| `id` | Chosen by the caller. No two resting orders can share one |
| `side` | `Buy` or `Sell` |
| `type` | `Limit`, `Market` or `IOC` |
| `price` | The worst price the order accepts. Ignored for a market order |
| `initialQuantity` | Size when sent |
| `remainingQuantity` | What is still unfilled. Starts equal to `initialQuantity` if left out |

Prices are whole numbers with four implied decimals, so 10,000 is $1.

| Type | Trades with | What happens to the leftover |
| --- | --- | --- |
| `Limit` | Prices at its limit or better | Rests in the book |
| `Market` | Any price | Cancelled |
| `IOC` | Prices at its limit or better | Cancelled |

### `std::optional<OrderError>`

Returned by the three functions that change the book. Empty means the action was accepted. Otherwise it holds
the reason, and the book and its events are unchanged.

Empty does not mean anything traded: a market order sent to an empty book is accepted and then cancelled.
Fills are only in the events, not in the return value. Returning them as well would record every fill twice,
and any change to a fill would have to be made in both places.

## Changing the book

### `addOrder(Order& order)`

Checks the order, matches it against the other side, then rests or cancels what is left.

- Changes the caller's `order`: `remainingQuantity` is what was left after matching. An order that has
  partly traded can't be sent again without resetting it.
- An ID can be used again once its order has left the book. The book only checks resting orders.

The checks run in this order, and the first one that fails is returned:

| Error | When |
| --- | --- |
| `DuplicateId` | An order with this ID is resting |
| `QuantityInvalid` | `remainingQuantity` differs from `initialQuantity`, or the quantity is 0 or over `maxOrderSize` (1,000,000,000) |
| `PriceInvalid` | On a limit or IOC order, the price is 0 or less, or over `maxOrderPrice` (10,000,000,000, which is $1,000,000) |

### `cancelOrder(OrderId orderId)`

Removes a resting order, and its price level if that was the last order there.

The only error is `IdNotFound`. It covers orders that never existed, were rejected, were already cancelled, or
were completely filled.

### `modifyOrder(OrderId orderId, Price newPrice, Quantity newQuantity)`

Changes the price and size of a resting order. `newQuantity` is what should be left from now on, so shares
that already traded don't count towards it.

| Change | What happens | Place in the queue |
| --- | --- | --- |
| Same price, same or smaller quantity | Reduced where it is | Kept |
| Same price, larger quantity | Removed, then added again | Back of the queue |
| Different price | Removed, then added again | Back of the queue at the new price |

- The order keeps its ID and side.
- If the new price crosses the spread, the order trades straight away.
- Changing nothing still counts as a reduction, and still writes events.

The checks run in this order: `IdNotFound`, `QuantityInvalid`, `PriceInvalid`. They all run before the order is
removed, so a bad modify can't lose the order. A quantity of 0 is rejected, not treated as a cancel.

## Reading the book

None of these change the book.

| Function | Returns | Work it does |
| --- | --- | --- |
| `getBestPrice(side)` | The highest bid or lowest ask, or empty if that side has no orders | Reads the first level |
| `quantityAt(side, price)` | Total quantity at one price level, or 0 if the level doesn't exist | Searches for one level |
| `totalQuantity(side)` | Total quantity over one side | Visits every level on that side |
| `orderCount(side)` | Number of resting orders on one side, not their quantity | Visits every level on that side |

## Events

Every accepted action adds events to a list inside the book. A rejected action adds none. The structs are in
`events.h`.

### What each action writes

| Action | Events, in order |
| --- | --- |
| Add | `EventAccepted`, then the fills, then the leftover |
| Each fill | `EventFilled`, then `EventBookUpdate` for the resting order's level |
| Leftover of a limit order | `EventBookUpdate` for its own level |
| Leftover of a market or IOC order | `EventCancelled` with `LeftoverOrder` |
| Cancel | `EventCancelled` with `UserCancelled`, then `EventBookUpdate` |
| Modify that reduces in place | `EventReduced`, then `EventBookUpdate` |
| Any other modify | `EventCancelled` with `OrderModification`, then `EventBookUpdate`, then everything an add writes |

- `EventBookUpdate` carries the new total at the level. 0 means the level is gone.
- `EventAccepted` has the full quantity, before any fills, and no price for a market order.
- `EventFilled` starts with `aggressor`, the side of the incoming order. A modify that crosses is the incoming order too.
- Nothing says an order is completely filled. The reader has to add up its fills.

### `Events takeEvents()`

Hands over every event since the last call, oldest first, and leaves the book's list empty. Without a call the
list keeps growing. The caller owns what it gets, so the book can be changed while looping over it.

## Printing

### `void printBook() const`

Prints the price, quantity and number of orders at every level, with the asks on top, the spread in the
middle and the bids below. Highest prices come first. A number longer than 8 characters makes its row wider,
because cutting it off would show a wrong number.

## Inside the book

Users of the book can't call these.

| Member | What it does |
| --- | --- |
| `bids`, `asks` | Maps from price to `Level`, sorted best first |
| `orders` | Finds a resting order from its ID, so a cancel doesn't search the levels |
| `events` | What has happened since the last `takeEvents()` |
| `orderValidation(price, quantity, type)` | The quantity and price checks that add and modify share |
| `matchOrders(incoming)` | Trades the incoming order against the best level on the other side until it is filled, its limit is reached or that side is empty. Removes filled orders and empty levels |
| `removeOrder(orderId, reason)` | Takes an order out of its level and out of `orders`, and writes the two events. Used by cancel and modify. The caller has to check that the order exists |
| `canMatch(side, price)` | Whether an order at this price would trade right now. Nothing calls it |

### One map type for both sides

Both sides are a `std::map<Price, Level, BestFirst>`. The `BestFirst` comparator stores its side and sorts
high to low for bids and low to high for asks, so `begin()` is the best price on either one.

Because the two maps have the same type, one piece of code can pick a side and then work on it. Buying and
selling used to have separate branches, where a fix made in one was easy to miss in the other. The
alternative was a template over two map types. That has no runtime cost, while this checks the side on every
comparison.

### `Level`

One price level: its orders, oldest first, and their total quantity.

| Function | What it does |
| --- | --- |
| `add(order)` | Puts the order at the back and returns an iterator to it |
| `remove(iterator)` | Takes out an order from anywhere in the queue |
| `reduce(iterator, quantity)` | Lowers an order's remaining quantity by this much, without moving it |
| `fillFront(quantity)` | Fills the oldest order by this much, and removes it if nothing is left |
| `front()` | The oldest order, which trades next |
| `totalQuantity()` | The stored total |
| `orderCount()`, `empty()` | How many orders are left, and whether there are none |

Every function that changes an order also changes the total, so reading the total never has to add up the
orders. Each `EventBookUpdate` needs it.

The orders are in a `std::list`, and `orders` stores the iterator that `add` returned. This works because a
list iterator stays valid when other orders are added or removed, and it lets a cancel go straight to its
order and unlink it.

### Order of steps in a fill

`matchOrders` writes `EventFilled` before it calls `fillFront`, because `fillFront` destroys the resting order
if it is completely filled, and the event needs its ID. It writes `EventBookUpdate` afterwards, so that the
total is the new one. `removeOrder` copies the order's side and price before removing it, for the same reason.
