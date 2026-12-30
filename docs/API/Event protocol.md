# Event protocol

Describes the code as of 2026-12-29. Anything designed but not written is under [[#Not built yet]].
Structs: `messages.h` for what traders receive, `events.h` for what the book writes
Sent by: [[Exchange]]. Read by: [[Trader]] and [[Tracker]]
Board: [[todo]]

This is what the exchange tells each participant, and when. The names and split follow Nasdaq: its public feed is [ITCH](https://nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHspecification.pdf) and its private order messages are [OUCH](https://www.nasdaqtrader.com/content/technicalsupport/specifications/TradingProducts/OUCH5.0.pdf). The messages are plain structs in a `std::variant`, not bytes.

## Choices

Confirmed 2026-12-28. The rest of this note assumes these four answers.

1. **Traders number their own orders.** A trader never sees the book's `OrderId`. See [[#Order numbers]].
2. **The public stream shows the best prices, price levels and trades, with no order numbers.** Traders can't work out their exact place in a queue. ITCH does show every resting order, so this is a simplification.
3. **A modify that moves an order reaches its owner as one message,** not as a cancel and then an accept.
4. **The public trade shows the aggressor's side.** Real participants can work this out from ITCH, because an execution there refers to the resting order, whose side is already known.

## Who receives what

| Something happens | Public, to every trader | Private, to the owner | To the tracker |
| --- | --- | --- | --- |
| Accept | nothing | `OrderAccepted` | `EventAccepted` |
| Fill | `PublicTrade` | `OrderFilled` to the buyer and to the seller | `EventFilled` |
| Shrink at the same price | nothing | `OrderReduced` | `EventReduced` |
| Any other modify | nothing | `OrderReplaced` | `EventCancelled`, then `EventAccepted` |
| Cancel, or a leftover dropped | nothing | `OrderCancelled` | `EventCancelled` |
| Reject | nothing | `ActionRejected` | nothing |
| Price level changes | `PublicLevel` | nothing | `EventBookUpdate` |
| The exchange finishes an action | `PublicQuote` | nothing | nothing |
| The market opens | `PublicQuote` with both sides empty | nothing | nothing |

The public only sees an accept, cancel or modify through the price levels and best prices it changes. An IOC order that finds nothing to trade with changes neither, so the other traders receive only a quote with the same prices as before.

## Order numbers

Each order has two numbers:

- **`OrderId`** is the book's number. The exchange hands it out, and only the book, the exchange and the tracker use it.
- **`ClientOrderId`** is the trader's own number. Each trader counts 1, 2, 3 and so on, and every private message uses it.

The exchange translates between them. This has three benefits over giving traders the `OrderId`:

- A trader knows its order's number before it sends the order. Once there are delays, it can cancel an order whose accept hasn't arrived yet.
- A trader can't name another trader's order, so it can't cancel one by mistake or on purpose.
- With a shared counter, the gap between a trader's own numbers would reveal how many orders everyone else sent.

The cost is a second lookup in the exchange, from trader and `ClientOrderId` to `OrderId`.

A trader never reuses a number, even if the order was rejected. The counter is private to the `Trader` base class, so a subclass can't get it wrong. The exchange relies on that and doesn't check for a repeat itself.

## Public messages

**`PublicQuote`** is the best bid and ask, which is all a trader needs for the mid and the spread.

| Field | Type | Meaning |
| --- | --- | --- |
| `bestBid` | `Price` | Highest price anyone is bidding. 0 if there are no bids |
| `bestAsk` | `Price` | Lowest price anyone is asking. 0 if there are no asks |

- It is the last message after every action, whether or not either price changed. The one exception is a cancel or modify that the exchange turns down without asking the book, described under [[#Rules]].
- 0 can't be confused with a real price, because the book rejects any resting order priced at 0 or below. A trader has to check for it before calculating a mid or spread.
- It doesn't come from a book event. After the book has finished, the exchange reads both prices with `getBestPrice`. A sweep through several levels therefore sends one quote, with the prices it ends on.
- Both prices are always sent, so a new quote replaces the old one completely.
- It carries no quantities.

**`PublicTrade`**

| Field | Type | Meaning |
| --- | --- | --- |
| `aggressor` | `Side` | Side of the incoming order |
| `price` | `Price` | The resting order's price |
| `quantity` | `Quantity` | Size of this fill |

**`PublicLevel`** has the same fields as `EventBookUpdate`.

| Field | Type | Meaning |
| --- | --- | --- |
| `side` | `Side` | Which side of the book |
| `price` | `Price` | Which level |
| `newTotal` | `Quantity` | Everything now resting there. 0 means the level is gone |

These apply to `PublicTrade` and `PublicLevel`:

- `newTotal` replaces the old total. It is not a change to add.
- An order that sweeps several resting orders sends one trade and one level message for each.
- A trader that registers before the market opens starts with an empty book and receives every message, so it needs no snapshot. One that registers later isn't told what is already resting.
- Most traders can ignore `PublicLevel`, because the best prices come from `PublicQuote`. It is for a strategy that looks at quantities deeper in the book, which can then keep its own levels.

Quotes and totals both include the reader's own orders. A market maker that takes the mid straight from `PublicQuote` may be following its own quotes. If its order is alone at the best price, the quote doesn't show the next price behind it. Finding that takes the levels, with its own open orders subtracted.

## Private messages

The order's number is called `id` in `OrderAccepted` and `orderId` in the others.

**`OrderAccepted`**

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | `ClientOrderId` | The trader's number for the order |
| `side` | `Side` | |
| `type` | `OrderType` | |
| `quantity` | `Quantity` | The full quantity, before any fills |
| `price` | `optional<Price>` | Empty for a market order, even if the trader gave one |

The trader already knows these fields. They are repeated so that its open orders can be built from messages alone.

**`OrderFilled`**

| Field | Type | Meaning |
| --- | --- | --- |
| `orderId` | `ClientOrderId` | |
| `side` | `Side` | The owner's side, so shares and cash can be updated without a lookup |
| `price` | `Price` | The resting order's price |
| `quantity` | `Quantity` | This fill only, not a running total |
| `liquidity` | `Liquidity` | `Maker` if this order was resting, `Taker` if it was the incoming order |

It doesn't say who was on the other side.

**`OrderReduced`**: the order keeps its place in the queue.

| Field | Type | Meaning |
| --- | --- | --- |
| `orderId` | `ClientOrderId` | |
| `newQuantity` | `Quantity` | What is left from now on, not the amount removed |

**`OrderReplaced`**: the order went to the back of the queue, and may be filled straight away if the new price crosses.

| Field | Type | Meaning |
| --- | --- | --- |
| `orderId` | `ClientOrderId` | |
| `newPrice` | `optional<Price>` | Always set in practice, because only a resting limit order can be modified. It is optional because it is copied from `EventAccepted` |
| `newQuantity` | `Quantity` | What is left from now on, before any fills the new price causes |

**`OrderCancelled`**

| Field | Type | Meaning |
| --- | --- | --- |
| `orderId` | `ClientOrderId` | |
| `quantity` | `Quantity` | What was left when it was cancelled |
| `reason` | `CancellationReason` | `UserCancelled` or `LeftoverOrder`, never `OrderModification` |

**`ActionRejected`**

| Field | Type | Meaning |
| --- | --- | --- |
| `actionType` | `ActionType` | What was refused: `New`, `Cancel` or `Modify` |
| `orderId` | `ClientOrderId` | The order it was about |
| `reason` | `OrderError` | |

A trader can receive `IdNotFound`, `QuantityInvalid` and `PriceInvalid`. A limit or IOC order sent without a price is a `PriceInvalid`. The exchange picks the `OrderId`, so `DuplicateId` would be a bug in the exchange. It also sets both quantities, so a `QuantityInvalid` caused by them being different would be one too.

### What each message does to an open order

| Message | Effect |
| --- | --- |
| `OrderAccepted` | Opens it with `quantity` remaining |
| `OrderFilled` | Subtracts `quantity`. At 0 the order is over, and no other message says so |
| `OrderReduced` | Remaining becomes `newQuantity` |
| `OrderReplaced` | Remaining becomes `newQuantity`, price becomes `newPrice` |
| `OrderCancelled` | The order is over |
| `ActionRejected` | Changes nothing. A rejected new order never opened, and `IdNotFound` on a cancel or modify means the order isn't open |

Because a moving modify is one message, `OrderCancelled` always means the order is over. If the owner saw the book's cancel and accept instead, every trader's open orders code would need a special case for it.

## What the tracker receives

The tracker gets every book event, unchanged and in the book's order. [[Orderbook#Events]] lists what each action writes. It gets no rejects, because the book writes no event for them, and it isn't told who owns an order.

Keeping the events unchanged means the book can be rebuilt from them, as `RebuiltBook` in the fuzz test does. The owner stays out of the events, so the book never learns who owns an order.

`EventFilled` has `aggressor`, a `Side`, as its first field. The order ID isn't needed as well: the aggressor's order is `buyerId` if the side is buy, and `sellerId` if it is sell. The aggressor is always the order going through `addOrder`, which includes a modify that crosses.

## Rules

1. **Batches.** Everything caused by one action is one batch. The exchange reads the events after the book has finished, and one batch is completely sent before the next action starts. A trader reads its whole inbox before it acts, so it never acts on part of a batch.
2. **Immediate.** An action runs as soon as a trader sends it, so its messages are already in the inboxes when `placeOrder`, `cancelOrder` or `modify` returns. The sender reads them the next time it wakes.
3. **Order.** Messages follow the order of the book's events. For one event, private messages come before the public one, and the buyer's `OrderFilled` comes before the seller's. `OrderReplaced` takes the place of the `EventAccepted`, after the message for the old level. `PublicQuote` belongs to no single event, so it comes last.
4. **Rejects.** When the book refuses an action, the batch is an `ActionRejected` to the sender and then a `PublicQuote` to everyone. When a cancel or modify uses a number the exchange has no record of, the book is never asked, and the batch is only the `ActionRejected`.
5. **One source for each fact.** Shares, cash and open orders come only from private messages. Prices come only from public ones. A trader sees its own fill in both streams, so counting both would count it twice.
6. **Trading with yourself.** If one trader owns both sides of a fill, it receives two `OrderFilled` messages, one per side. While there is only one noise trader, every fill is like this.
7. **Every accepted order ends once,** by being filled to 0 or by one `OrderCancelled`, or it is still open.

No message carries a time, and nothing passes one alongside.

## Example: a market maker's quote is filled

Trader 2 is a market maker. Its order 5 sells 10 @ 101 (`OrderId` 40). Trader 3's order 1 sells 10 @ 102 (`OrderId` 38). Trader 1 sends its order 7, a limit buy for 15 @ 102, which becomes `OrderId` 41. There are no other orders in the book.

| To the tracker | Private | Public |
| --- | --- | --- |
| accepted: 41, buy limit 15 @ 102 | to 1: order 7 accepted, buy limit 15 @ 102 | |
| filled: buyer 41, seller 40, 10 @ 101, aggressor buy | to 1: order 7 bought 10 @ 101, taker<br>to 2: order 5 sold 10 @ 101, maker | trade: 10 @ 101, aggressor buy |
| book update: sell 101, total 0 | | level: sell 101, total 0 |
| filled: buyer 41, seller 38, 5 @ 102, aggressor buy | to 1: order 7 bought 5 @ 102, taker<br>to 3: order 1 sold 5 @ 102, maker | trade: 5 @ 102, aggressor buy |
| book update: sell 102, total 5 | | level: sell 102, total 5 |
| | | quote: bid 0 (none), ask 102 |

What each one knows afterwards:

- **The market maker** knows it sold 10 @ 101 as the maker, and that its order is over. From the public stream it sees that the buyer carried on to 102, but not who it was.
- **Trader 1** knows it bought 15 for 1,520 in total and paid the spread to do it.
- **Trader 3** knows it has 5 left at 102.
- **The tracker** knows which orders traded with which, but not whose they were.

## Example: a modify that moves a quote

Trader 2 moves its order 6 (`OrderId` 43), a buy for 10, from 98 to 99. It is the only buy order, and the best ask is 101.

| To the tracker | Private, to 2 | Public |
| --- | --- | --- |
| cancelled: 43, 10 left, `OrderModification` | | |
| book update: buy 98, total 0 | | level: buy 98, total 0 |
| accepted: 43, buy limit 10 @ 99 | order 6 replaced, now 10 @ 99 | |
| book update: buy 99, total 10 | | level: buy 99, total 10 |
| | | quote: bid 99, ask 101 |

The exchange doesn't pass on the `OrderModification` cancel. It remembers that it saw one, and sends the next accept in the batch as `OrderReplaced`. That is safe because the book checks the new price and quantity before it removes the order, so the accept for the same order always follows.

## Not built yet

None of this is in the code.

**The request queue.** A trader's request will join the back of a queue in the exchange, which handles one at a time, instead of running immediately. That replaces rule 2. The plan is in [[Step 2 Put the exchange in front of the book]].

**Ownership in the full stream.** Two messages would tell the tracker what the book can't. Their structs are in `messages.h`, but nothing sends them. [[12 Give traders names]] needs both.

- `OrderAssigned`: `OrderId`, trader number and `ClientOrderId`. It would come just before the order's first `EventAccepted`. A modify keeps its `OrderId`, so it wouldn't send another.
- `RejectedAction`: trader number, plus the fields of `ActionRejected`.

**Delays.** Two things to settle when traders get them:

- **Order between streams.** If a trader's private and public messages have different delays, order only holds within each stream. Rule 5 already keeps traders from depending on it.
- **Modifies that cross a fill.** The new quantity is what should be left, not counting shares already filled. If a trader modifies an order to 10 while a fill for 4 is on its way, it can end up trading 14. OUCH avoids this by treating the new size as a limit on the total, including shares already filled.
