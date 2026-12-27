# Orderbook

A single-instrument limit order book. It matches incoming orders by price, then by arrival time, and
stores whatever is left of limit orders.

This describes the code as it is on 2026-12-26. Functions that the structure rewrite will change are
marked, and [[#What the rewrite will change]] lists the changes together. The messages traders will
receive are in [[Event protocol]].

## Example
```CPP
OrderBook book;
Order ask{1, Side::Sell, OrderType::Limit, 100, 10};
Order bid{2, Side::Buy,  OrderType::Limit, 105, 15};

book.addOrder(ask);                // rests, no trades
auto result = book.addOrder(bid);  // one trade: 10 @ 100
// bid.remainingQuantity == 5, and those 5 now rest at 105
```

- Best price trades first. At equal prices, trades the oldest first.
- Trades happen at the **resting** order price, not incoming.
- A partially filled resting order maintains its spot in the queue
- Market orders never rest, they fill and drop
- Rejected orders do not mess with book order

## What you pass in and get back

### `Order`

| Field | Meaning |
| --- | --- |
| `id` | Chosen by the caller. No two resting orders can share one |
| `side` | `Buy` or `Sell` |
| `orderType` | `Limit`, `Market` or `IOC` |
| `price` | The worst price the order accepts. Ignored for a market order |
| `initialQuantity` | Size when sent |
| `remainingQuantity` | What is still unfilled. Starts equal to `initialQuantity` if left out |

| Type | Trades with | What happens to the leftover |
| --- | --- | --- |
| `Limit` | Prices at its limit or better | Rests in the book |
| `Market` | Any price | Cancelled |
| `IOC` | Prices at its limit or better | Cancelled |

### `OrderResult<T>`

Returned by the three functions that change the book.

- `Error` is empty if the action was accepted. Otherwise it holds the reason, and the book and the event
  buffer are unchanged.
- `ok()` is true when there is no error. It does not mean anything traded: a market order sent to an empty
  book is ok.
- `value` holds the trades, or a `bool` for a cancel. Each `Trade` is one fill, with the buyer's half in
  `GetBidTrade()` and the seller's half in `GetAskTrade()`. Both halves carry the resting order's price.

## Changing the book

### `OrderResult<Trades> addOrder(Order& order)`

Checks the order, matches it against the other side, then rests or cancels what is left.

- Returns one `Trade` per resting order it traded with, in the order they happened.
- Changes the caller's `order`: `remainingQuantity` is what was left after matching. An order that has
  partly traded can't be sent again without resetting it.
- An ID can be used again once its order has left the book. The book only checks resting orders.

The checks run in this order, and the first one that fails is returned:

| Error | When |
| --- | --- |
| `DuplicateId` | An order with this ID is resting |
| `IncompleteArrival` | `remainingQuantity` differs from `initialQuantity` |
| `QuantityNonPositive` | The quantity is 0 |
| `QuantityTooLarge` | The quantity is over `maxOrderSize` (1,000,000,000) |
| `PriceNonPositive` | The price is 0 or less, on a limit or IOC order |

*The rewrite changes this function.*

### `OrderResult<bool> cancelOrder(OrderId orderId)`

Removes a resting order, and its price level if that was the last order there.

- `value` is true if the order was removed.
- The only error is `IdNotFound`. It covers orders that never existed, were rejected, were already
  cancelled, or were completely filled.

*The rewrite changes what this function returns.*

### `OrderResult<Trades> modifyOrder(OrderId orderId, Price price, Quantity quantity)`

Changes the price and size of a resting order. `quantity` is what should be left from now on, so shares
that already traded don't count towards it.

| Change | What happens | Place in the queue |
| --- | --- | --- |
| Same price, same or smaller quantity | Reduced where it is | Kept |
| Same price, larger quantity | Removed, then added again | Back of the queue |
| Different price | Removed, then added again | Back of the queue at the new price |

- The order keeps its ID and side.
- If the new price crosses the spread, the order trades straight away, and those trades are returned.
- Changing nothing still counts as a reduction, and still writes events.

The checks run in this order: `IdNotFound`, `PriceNonPositive`, `QuantityNonPositive`,
`QuantityTooLarge`. A quantity of 0 is rejected, not treated as a cancel.

*The rewrite changes what this function returns.*

## Reading the book

None of these change the book.

| Function | Returns |
| --- | --- |
| `getBestBid()` | Highest price anyone is bidding, or empty if there are no bids |
| `getBestAsk()` | Lowest price anyone is asking, or empty if there are no asks |
| `getQuantityAt(side, price)` | Total quantity at one price level, or 0 if the level doesn't exist |
| `getBidQuantity()` | Total quantity over all bids |
| `getAskQuantity()` | Total quantity over all asks |
| `getBidSize()` | Number of resting bid orders, not their quantity |
| `getAskSize()` | Number of resting ask orders, not their quantity |
| `getBookSize()` | Number of resting orders on both sides |

`getBidQuantity`, `getAskQuantity`, `getBidSize` and `getAskSize` visit every price level each time they are
called. The others don't.

## Events

Every accepted action adds events to a buffer inside the book. A rejected action adds none.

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
- `EventAccepted` has no price for a market order.
- `EventFilled` starts with `aggressor`, the side of the incoming order. A modify that crosses is the incoming order too.
- Nothing says an order is completely filled. The reader has to add up its fills.

### `const Buffer& getEventBuffer() const`

Returns every event since the last clear, oldest first. This is a reference to the book's own buffer, not a
copy, so don't change or clear the book while looping over it.

*The rewrite may replace this function.*

### `void clearEventBuffer()`

Empties the buffer. The book never does this itself, so without it the buffer keeps growing. The simulator
calls it after every action.

*The rewrite may replace this function.*

## Printing

### `void printBook() const`

Prints the price, quantity and number of orders at every level, with the asks on top, the spread in the
middle and the bids below. Highest prices come first.

It throws if a value is longer than 8 characters, so a level of 100,000,000 or more can't be printed. See
[[06 Fix printBook on large values]].

### `void printBuffer() const`

Prints every event in the buffer, one per line. It doesn't clear them.

## Inside the book

Users of the book can't call these.

| Member | What it does |
| --- | --- |
| `bids`, `asks` | Price levels sorted best first. Each level holds its total quantity and its orders, oldest first |
| `orders` | Finds a resting order from its ID, so a cancel doesn't search the levels |
| `matchOrders(incoming)` | Trades the incoming order against the best level on the other side until it is filled, its limit is reached or that side is empty. Removes filled orders and empty levels |
| `removeOrder(orderId, reason)` | Takes an order out of its level and out of `orders`, and writes the two events. Used by cancel and modify. The caller has to check that the order exists |
| `orderExists(orderId)` | Whether the order is resting |
| `canMatch(side, price)` | Whether an order at this price would trade right now. Nothing calls it |

## What the rewrite will change

Decided in [[Step 1 Define the messages]] and [[Step 2 Put the exchange in front of the book]]:

- `addOrder` leaves the caller's order unchanged, so the last line of the example above will be wrong.
- `addOrder`, `cancelOrder` and `modifyOrder` return only an optional error. Fills are read from the events,
  and `Trade`, `TradeInfo`, `Trades` and `OrderResult` are removed.
- Traders go through the exchange, which reads the events after each action and then clears them. The book
  still doesn't know who owns an order.

Suggested but not decided:

- One `takeEvents()` in place of `getEventBuffer()` and `clearEventBuffer()`. It would hand over the events
  and leave the buffer empty.
