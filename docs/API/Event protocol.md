# Event protocol

Status: confirmed 2026-12-28. `PublicQuote` was added 2026-12-29 and isn't built yet. The exchange sends the other public messages and all the private ones, but not the full stream yet
Covers: [[Step 1 Define the messages]]
Used by: [[Step 2 Put the exchange in front of the book]], [[Step 3 Change the trader interface]]
Board: [[todo]]

This is what the exchange tells each participant, and when. The names and split follow Nasdaq: its public feed is [ITCH](https://nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHspecification.pdf) and its private order messages are [OUCH](https://www.nasdaqtrader.com/content/technicalsupport/specifications/TradingProducts/OUCH5.0.pdf). The messages stay plain structs in a `std::variant`, not bytes.

## Choices

Confirmed 2026-12-28. The rest of this note assumes these four answers.

1. **Traders number their own orders.** A trader never sees the book's `OrderId`. See [[#Order numbers]].
2. **The public stream shows the best prices, price levels and trades, with no order numbers.** Traders can't work out their exact place in a queue. ITCH does show every resting order, so this is a simplification.
3. **A modify that moves an order reaches its owner as one message,** not as a cancel and then an accept.
4. **The public trade shows the aggressor's side.** Real participants can work this out from ITCH, because an execution there refers to the resting order, whose side is already known.

## Who receives what

| Something happens             | Public, to every trader | Private, to the owner                        | Full, to the tracker                   |
| ----------------------------- | ----------------------- | -------------------------------------------- | -------------------------------------- |
| Accept                        | nothing                 | `OrderAccepted`                              | `OrderAssigned`, then `EventAccepted`  |
| Fill                          | `PublicTrade`           | `OrderFilled` to the buyer and to the seller | `EventFilled`                          |
| Shrink at the same price      | nothing                 | `OrderReduced`                               | `EventReduced`                         |
| Any other modify              | nothing                 | `OrderReplaced`                              | `EventCancelled`, then `EventAccepted` |
| Cancel, or a leftover dropped | nothing                 | `OrderCancelled`                             | `EventCancelled`                       |
| Reject                        | nothing                 | `ActionRejected`                             | `RejectedAction`                       |
| Price level changes           | `PublicLevel`           | nothing                                      | `EventBookUpdate`                      |
| Best bid or ask changes       | `PublicQuote`           | nothing                                      | nothing                                |

An accept, cancel or modify is only visible to the public through the price levels and best prices it changes. An IOC order that finds nothing to trade with is invisible to everyone but its sender.

## Order numbers

Each order has two numbers:

- **`OrderId`** is the book's number. The exchange hands it out, and only the book, the exchange and the full stream use it.
- **`ClientOrderId`** is the trader's own number. Each trader counts 1, 2, 3 and so on, and every private message uses it.

The exchange translates between them. This has three benefits over giving traders the `OrderId`:

- A trader knows its order's number before it sends the order. Once there are delays, it can cancel an order whose accept hasn't arrived yet.
- A trader can't name another trader's order, so it can't cancel one by mistake or on purpose.
- With a shared counter, the gap between a trader's own numbers would reveal how many orders everyone else sent.

The cost is a second lookup in the exchange, from trader and `ClientOrderId` to `OrderId`.

A number is never reused, even if the order was rejected. The shared trader class from step 3 does the counting, so a repeated or skipped number is a bug in our code and should stop the program.

This answers two open questions. A trader learns an order's number by choosing it, and the `OrderId` counter moves into the exchange. That replaces the decision in the old ticket 07, where the simulator passed the ID to the trader.

## Public messages

**`PublicQuote`** is the best bid and ask, which is all a trader needs for the mid and the spread.

| Field | Type | Meaning |
| --- | --- | --- |
| `bestBid` | `optional<Price>` | Highest price anyone is bidding. Empty if there are no bids |
| `bestAsk` | `optional<Price>` | Lowest price anyone is asking. Empty if there are no asks |

- It is sent at most once per batch, as the last message, and only if either price differs from the last quote sent. Before the first quote, both count as empty.
- It doesn't come from a book event. After the book has finished, the exchange reads both prices with `getBestPrice`. A sweep through several levels therefore sends one quote, with the prices it ends on.
- Both prices are always sent, so a new quote replaces the old one completely.
- It carries no quantities. A change in size at the best price sends a `PublicLevel` but no quote.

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
- Every trader starts with an empty book and receives every message from the start, so no snapshot is needed.
- Most traders can ignore `PublicLevel`, because the best prices come from `PublicQuote`. It is for a strategy that looks at quantities deeper in the book, which can then keep its own levels.

Quotes and totals both include the reader's own orders. A market maker that takes the mid straight from `PublicQuote` may be following its own quotes. If its order is alone at the best price, the quote doesn't show the next price behind it. Finding that takes the levels, with its own open orders subtracted.

## Private messages

**`OrderAccepted`**

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | `ClientOrderId` | The trader's number for the order |
| `side` | `Side` | |
| `type` | `OrderType` | |
| `quantity` | `Quantity` | The full quantity, before any fills |
| `price` | `optional<Price>` | Empty for a market order |

The trader already knows these fields. They are repeated so that its open orders can be built from messages alone.

**`OrderFilled`**

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | `ClientOrderId` | |
| `side` | `Side` | The owner's side, so shares and cash can be updated without a lookup |
| `price` | `Price` | |
| `quantity` | `Quantity` | This fill only, not a running total |
| `liquidity` | `Maker` or `Taker` | Maker if this order was resting, taker if it was the incoming order |

It doesn't say who was on the other side.

**`OrderReduced`**:The order keeps its place in the queue.

| Field         | Type            | Meaning                  |
| ------------- | --------------- | ------------------------ |
| `id`          | `ClientOrderId` |                          |
| `newQuantity` | `Quantity`      | New "Remaining Quantity" |


**`OrderReplaced`**: `id`, `newPrice` and `newQuantity`. The order went to the back of the queue, and may be filled straight away if the new price crosses.

| Field         | Type            | Meaning |
| ------------- | --------------- | ------- |
| `id`          | `ClientOrderId` |         |
| `newPrice`    | `Price`         |         |
| `newQuantity` | `Quantity`      |         |


**`OrderCancelled`**

| Field      | Type                 | Meaning                                                       |
| ---------- | -------------------- | ------------------------------------------------------------- |
| `id`       | `ClientOrderId`      |                                                               |
| `quantity` | `Quantity`           | What was left when it was cancelled                           |
| `reason`   | `CancellationReason` | `UserCancelled` or `LeftoverOrder`, never `OrderModification` |

**`ActionRejected`**

| Field | Type | Meaning |
| --- | --- | --- |
| `action` | `New`, `Cancel` or `Modify` | What was refused |
| `id` | `ClientOrderId` | The order it was about |
| `reason` | `OrderError` | |

A trader can receive `IdNotFound`, `QuantityInvalid` and `PriceInvalid`. The exchange picks the `OrderId`, so `DuplicateId` would be a bug in the exchange. It also sets both quantities, so a `QuantityInvalid` caused by them being different would be one too.

### What each message does to an open order

| Message          | Effect                                                                                                                |
| ---------------- | --------------------------------------------------------------------------------------------------------------------- |
| `OrderAccepted`  | Opens it with `quantity` remaining                                                                                    |
| `OrderFilled`    | Subtracts `quantity`. At 0 the order is over, and no other message says so                                            |
| `OrderReduced`   | Remaining becomes `newQuantity`                                                                                       |
| `OrderReplaced`  | Remaining becomes `newQuantity`, price becomes `newPrice`                                                             |
| `OrderCancelled` | The order is over                                                                                                     |
| `ActionRejected` | Changes nothing. A rejected new order never opened, and `IdNotFound` on a cancel or modify means the order isn't open |

Because a moving modify is one message, `OrderCancelled` always means the order is over. If the owner saw the book's cancel and accept instead, the shared open orders code would need a special case for it.

## Full stream

The full stream is every book event, unchanged and in the book's order, plus two messages that only the exchange can write:

- **`OrderAssigned`**: `OrderId`, trader number and `ClientOrderId`. It comes just before the order's first `EventAccepted`, and is how the tracker learns who owns the order. A modify keeps its `OrderId`, so it doesn't send another.
- **`RejectedAction`**: trader number, plus the fields of `ActionRejected`.

All seven types go in one variant, so a type the tracker doesn't handle still fails to compile. `PublicQuote` isn't one of them, because the best prices can be worked out from the book events. Keeping the book events unchanged means the book can be rebuilt from a saved run, as `RebuiltBook` in the fuzz test already does. The owner stays out of the book's events, so the book still never learns who owns an order.

### One change to the book's events

`EventFilled` has `aggressor`, a `Side`, as its first field. The order ID isn't needed as well: the aggressor's order is `buyerId` if the side is buy, and `sellerId` if it is sell. The aggressor is always the order going through `addOrder`, which includes a modify that crosses.

## Rules

1. **Batches.** Everything caused by one action is one batch. The exchange reads the events after the book has finished, and a trader acts only after its whole batch has arrived. Traders place their own orders. A request joins the back of the exchange's queue, and the exchange handles one at a time. A trader wakes when it receives messages, and reads its whole inbox before it acts. A rejected action's batch is just the reject.
2. **Order.** Messages follow the order of the book's events. For one event, private messages come before the public one. `OrderReplaced` takes the place of the `EventAccepted`, after the message for the old level. `PublicQuote` belongs to no single event, so it comes last in the batch.
3. **Time.** It is passed alongside each message and isn't a field.
4. **One source for each fact.** Shares, cash and open orders come only from private messages. Prices come only from public ones. A trader sees its own fill in both streams, so counting both would count it twice.
5. **Trading with yourself.** If one trader owns both sides of a fill, it receives two `OrderFilled` messages, one per side. This will be common while there is only one noise trader.
6. **Every accepted order ends once,** by being filled to 0 or by one `OrderCancelled`, or it is still open.

## Example: a market maker's quote is filled

Trader 2 is the market maker. Its order 5 sells 10 @ 101 (`OrderId` 40). Trader 3's order 1 sells 10 @ 102 (`OrderId` 38). Trader 1 sends its order 7, a limit buy for 15 @ 102, which becomes `OrderId` 41. There are no other orders in the book.

| Full stream | Private | Public |
| --- | --- | --- |
| assigned: 41 is trader 1's order 7 | | |
| accepted: 41, buy limit 15 @ 102 | to 1: order 7 accepted, buy limit 15 @ 102 | |
| filled: buyer 41, seller 40, 10 @ 101, aggressor buy | to 1: order 7 bought 10 @ 101, taker<br>to 2: order 5 sold 10 @ 101, maker | trade: 10 @ 101, aggressor buy |
| book update: sell 101, total 0 | | level: sell 101, total 0 |
| filled: buyer 41, seller 38, 5 @ 102, aggressor buy | to 1: order 7 bought 5 @ 102, taker<br>to 3: order 1 sold 5 @ 102, maker | trade: 5 @ 102, aggressor buy |
| book update: sell 102, total 5 | | level: sell 102, total 5 |
| | | quote: no bid, ask 102 |

What each one knows afterwards:

- **The market maker** knows it sold 10 @ 101 as the maker, and that its order is over. From the public stream it sees that the buyer carried on to 102, but not who it was.
- **Trader 1** knows it bought 15 for 1,520 in total and paid the spread to do it.
- **Trader 3** knows it has 5 left at 102.
- **The tracker** knows all of this and who traded with whom, which is what markouts by type of trader need.

## Example: a modify that moves a quote

Trader 2 moves its order 6 (`OrderId` 43), a buy for 10, from 98 to 99. It is the only buy order, and the best ask is 101.

| Full stream | Private, to 2 | Public |
| --- | --- | --- |
| cancelled: 43, 10 left, `OrderModification` | | |
| book update: buy 98, total 0 | | level: buy 98, total 0 |
| accepted: 43, buy limit 10 @ 99 | order 6 replaced, now 10 @ 99 | |
| book update: buy 99, total 10 | | level: buy 99, total 10 |
| | | quote: bid 99, ask 101 |

The exchange doesn't pass on the `OrderModification` cancel. In the current book, the accept for the same order always follows in the same batch.

## Later: delays

Two things to settle when traders get delays:

- **Order between streams.** If a trader's private and public messages have different delays, order only holds within each stream. Rule 4 already keeps traders from depending on it.
- **Modifies that cross a fill.** The new quantity is what should be left, not counting shares already filled. If a trader modifies an order to 10 while a fill for 4 is on its way, it can end up trading 14. OUCH avoids this by treating the new size as a limit on the total, including shares already filled.
